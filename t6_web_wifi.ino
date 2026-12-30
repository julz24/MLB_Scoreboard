// ============================================================
//  t6_web_wifi.ino - Web UI (/api/state, /api/set), identifiants WiFi, portail captif.
//  Onglet du croquis MLB_Scoreboard : l'IDE Arduino colle les onglets .ino a la
//  suite de MLB_Scoreboard.ino, par ordre alphabetique (t1, t2, ... t7).
// ============================================================

#include "web_ui.h"
#include "mdns.h"   // API mDNS d'ESP-IDF : nom modifiable sans redemarrer, recherche asynchrone des autres tableaux

// ====================== NOM DU TABLEAU ET AUTRES TABLEAUX ======================
// Chaque tableau s'annonce en mDNS sous <nom>.local avec le service _scoreboard._tcp (TXT p = panneaux,
// v = version). La page d'accueil liste les autres tableaux trouves sur le meme WiFi.

// Nom permis : minuscules, chiffres, tirets (pas en debut ni en fin), 24 caracteres. Meme regle que la web UI.
String cleanBoardName(const String& in) {
  String o; bool dash = false;
  for (size_t i = 0; i < in.length(); i++) {
    char c = tolower((unsigned char)in[i]);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      if (dash && o.length()) { if (o.length() >= 23) break; o += '-'; }
      dash = false;
      if (o.length() >= 24) break;
      o += c;
    } else dash = true;
  }
  return o;
}

// Nom reellement annonce : si un autre appareil a deja ce nom, le mDNS en prend un autre (nom-2).
String boardHost() {
  char h[64] = "";
  if (mdns_hostname_get(h) == ESP_OK && h[0]) return String(h);
  return String(cfgName);
}

void mdnsStart() {
  if (!MDNS.begin(cfgName)) { logAdd("mDNS: echec du demarrage"); return; }
  MDNS.addService("http", "tcp", 80);
  MDNS.addService("scoreboard", "tcp", 80);
  MDNS.addServiceTxt("scoreboard", "tcp", "p", String(cfgPanels));
  MDNS.addServiceTxt("scoreboard", "tcp", "v", FW_VERSION);
  logAdd("mDNS: http://" + String(cfgName) + ".local");
}

// Nouveau nom choisi dans la web UI : applique tout de suite (mDNS), et au DHCP au prochain bail.
void boardRename() {
  mdns_hostname_set(cfgName);
  mdns_instance_name_set(cfgName);
  WiFi.setHostname(cfgName);
  logAdd("Nom du tableau: " + String(cfgName) + " -> http://" + String(cfgName) + ".local");
}

// --- Recherche des autres tableaux : lancee par la page d'accueil (/api/boards), au plus aux 30 s,
//     resultats recuperes par loop() sans bloquer (la recherche dure 3 s). ---
#define MAX_BOARDS 8
struct BoardInfo { char name[25]; char ip[16]; uint8_t panels; };
BoardInfo boards[MAX_BOARDS];
int boardCount = 0;
static mdns_search_once_t* boardSearch = nullptr;
static unsigned long boardScanAt = 0;
static bool boardScanned = false;

void boardScanStart() {
  if (boardSearch || (boardScanned && millis() - boardScanAt < 30000)) return;
  boardScanned = true;
  boardScanAt = millis();
  boardSearch = mdns_query_async_new(NULL, "_scoreboard", "_tcp", MDNS_TYPE_PTR, 3000, MAX_BOARDS + 4, NULL);
}

void boardScanStep() {
  if (!boardSearch) return;
  mdns_result_t* res = nullptr;
  uint8_t n = 0;
  if (!mdns_query_async_get_results(boardSearch, 0, &res, &n)) return;   // recherche pas finie
  mdns_query_async_delete(boardSearch);
  boardSearch = nullptr;
  String me = WiFi.localIP().toString();
  int c = 0;
  for (mdns_result_t* r = res; r && c < MAX_BOARDS; r = r->next) {
    char ip[16] = "";
    for (mdns_ip_addr_t* a = r->addr; a; a = a->next)
      if (a->addr.type == ESP_IPADDR_TYPE_V4) { snprintf(ip, sizeof(ip), IPSTR, IP2STR(&a->addr.u_addr.ip4)); break; }
    if (!ip[0] || me == ip) continue;                       // pas d'adresse, ou ce tableau-ci
    bool dup = false;
    for (int i = 0; i < c; i++) if (!strcmp(boards[i].ip, ip)) dup = true;
    if (dup) continue;
    BoardInfo& b = boards[c];
    strlcpy(b.name, r->hostname ? r->hostname : (r->instance_name ? r->instance_name : "?"), sizeof(b.name));
    b.panels = 0;
    for (size_t t = 0; t < r->txt_count; t++)
      if (r->txt[t].key && r->txt[t].value && !strcmp(r->txt[t].key, "p")) b.panels = atoi(r->txt[t].value);
    strlcpy(b.ip, ip, sizeof(b.ip));
    c++;
  }
  if (res) mdns_query_results_free(res);
  boardCount = c;
}

void handleBoards() {
  boardScanStart();
  String j = "{\"b\":[";
  for (int i = 0; i < boardCount; i++) {
    if (i) j += ",";
    j += "{\"n\":\"" + wxJsonEsc(boards[i].name) + "\",\"ip\":\"" + String(boards[i].ip) + "\",\"p\":" + String(boards[i].panels) + "}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

// --- "Afficher l'adresse" (et confirmation d'un nouveau nom) : <nom>.local et l'IP, plein ecran ---
unsigned long identUntil = 0;
bool identDrawn = false;
void identShow(unsigned long ms) { identUntil = millis() + ms; identDrawn = false; }

static void identLine(const String& s, int y, int size, uint16_t col) {
  int w = (int)s.length() * 6 * size - size;
  dma->setTextSize(size);
  dma->setTextColor(col);
  dma->setCursor(max(0, (W - w) / 2), y);
  dma->print(s);
}
static void drawIdent() {
  dma->fillScreen(0);
  dma->setFont();
  dma->setTextWrap(false);
  String host = boardHost() + ".local";
  if ((int)host.length() * 6 - 1 > W) host = boardHost();          // trop long pour 2 panneaux : sans ".local"
  int sz = ((int)host.length() * 12 - 2 <= W - 4) ? 2 : 1;
  identLine(host, sz == 2 ? 2 : 6, sz, C(239, 159, 39));
  identLine(WiFi.localIP().toString(), 22, 1, C(255, 255, 255));
}
// Vrai tant que l'adresse est a l'ecran (loop() ne dessine rien d'autre).
bool identTick(unsigned long now) {
  if (!identUntil) return false;
  if ((long)(now - identUntil) >= 0) { identUntil = 0; dirty = true; return false; }
  if (!identDrawn) { drawIdent(); dma->show(); identDrawn = true; }
  return true;
}

void applyLive() { dma->setBrightness8(cfgBright); }

void handleState() {
  String j = "{";
  j += "\"bright\":" + String(cfgBright);
  j += ",\"speed\":" + String(cfgRotationSec);
  j += ",\"fav\":" + String(cfgFavTeam);
  j += ",\"liveMlb\":" + String(cfgLiveOnlyMLB ? "true" : "false");
  j += ",\"liveNhl\":" + String(cfgLiveOnlyNHL ? "true" : "false");
  j += ",\"screen\":" + String(screenOn() ? "true" : "false");
  j += ",\"schOn\":" + String(cfgSchedOn ? "true" : "false");
  j += ",\"schDays\":" + String(cfgSchedDays);
  j += ",\"schOff\":" + String(cfgSchedOff);
  j += ",\"schOnT\":" + String(cfgSchedOnT);
  j += ",\"wxforce\":" + String(cfgForceWeather ? "true" : "false");
  j += ",\"scroll\":" + String(cfgScroll ? "true" : "false");
  j += ",\"sspd\":" + String(cfgScrollSpd);
  j += ",\"tvd\":" + String(cfgTvDelay);
  j += ",\"wxmode\":" + String(cfgWxMode);
  j += ",\"wxomin\":" + String(cfgWxOvrMin);
  j += ",\"wxo\":" + String(wxOverride() ? (wxOvrForever ? 2 : 1) : 0);
  j += ",\"wxol\":" + String(wxOvrOn && !wxOvrForever ? (long)(wxOvrUntil - millis()) / 1000 : 0);
  j += ",\"wildcard\":" + String(cfgWildCard ? "true" : "false");
  j += ",\"wcNhl\":" + String(cfgWildCardNHL ? "true" : "false");
  j += ",\"showStMlb\":" + String(standUser[1] ? "true" : "false");
  j += ",\"showStNhl\":" + String(standUser[0] ? "true" : "false");
  j += ",\"showStNfl\":" + String(standUser[2] ? "true" : "false");
  j += ",\"spNfl\":" + String(cfgSportNFL ? "true" : "false");
  j += ",\"liveNfl\":" + String(cfgLiveOnlyNFL ? "true" : "false");
  j += ",\"favNfl\":\"" + String(cfgFavTeamNFL) + "\"";
  j += ",\"gamesNfl\":" + String(gameCountNFL);
  j += ",\"lang\":" + String(cfgLang);
  j += ",\"fw\":\"" FW_VERSION "\"";
  j += ",\"fwLatest\":\"" + String(fwLatest) + "\"";
  j += ",\"fwStat\":" + String(fwStat);
  j += ",\"fwProg\":" + String(fwProgress);
  j += ",\"fwErr\":" + String(fwErrCode);
  j += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  j += ",\"name\":\"" + String(cfgName) + "\"";
  j += ",\"host\":\"" + boardHost() + "\"";
  j += ",\"panels\":" + String(cfgPanels);
  j += ",\"panWant\":" + String(panFailWant);
  { const esp_partition_t* run = esp_ota_get_running_partition();   // espace programme : firmware / partition
    j += ",\"appUsed\":" + String(ESP.getSketchSize()) + ",\"appSlot\":" + String(run ? run->size : 0); }
  j += ",\"pinM\":[";
  for (int k = 0; k < NSPORT; k++) j += (k ? "," : "") + String(cfgPin[k]);
  j += "]";
  j += ",\"tord\":[";
  for (int k = 0; k < NSPORT; k++) j += (k ? "," : "") + String(cfgTileOrd[k]);
  j += "]";
  j += ",\"rssi\":" + String(WiFi.RSSI());
  j += ",\"games\":" + String(gameCount);
  j += ",\"favidx\":" + String(favIdx);
  j += ",\"spMlb\":" + String(cfgSportMLB ? "true" : "false");
  j += ",\"spNhl\":" + String(cfgSportNHL ? "true" : "false");
  j += ",\"favNhl\":\"" + String(cfgFavTeamNHL) + "\"";
  j += ",\"altNhl\":\"" + String(cfgAltNHL) + "\"";
  j += ",\"altNhlAv\":\"";   // equipes qui ont un logo alternatif
  for (int i = 0; i < NHL_ALT_LOGO_COUNT; i++) { if (i) j += ","; j += NHL_ALT_LOGOS[i].abbr; }
  j += "\"";
  j += ",\"remixNhl\":\"" + String(cfgRemixNHL) + "\"";
  j += ",\"remixNhlAv\":\"";   // equipes qui ont un logo Hometown remix
  for (int i = 0; i < NHL_REMIX_LOGO_COUNT; i++) { if (i) j += ","; j += NHL_REMIX_LOGOS[i].abbr; }
  j += "\"";
  j += ",\"gamesNhl\":" + String(gameCountNHL);
  j += ",\"wideNhl\":" + String(cfgWideNHL ? "true" : "false");
  j += ",\"goalAnim\":" + String(cfgGoalAnimNHL ? "true" : "false");
  j += ",\"tdAnim\":" + String(cfgGoalAnimNFL ? "true" : "false");
  j += ",\"winAnim\":" + String(cfgWinAnim ? "true" : "false");
  j += ",\"rkCfp\":" + String(cfgRankCFP ? "true" : "false");
  j += ",\"top25Poll\":\"" + String(top25Type) + "\"";
  j += ",\"spPwhl\":" + String(cfgSportPWHL ? "true" : "false");
  j += ",\"favPwhl\":\"" + String(cfgFavTeamPWHL) + "\"";
  j += ",\"livePwhl\":" + String(cfgLiveOnlyPWHL ? "true" : "false");
  j += ",\"showStPwhl\":" + String(standUser[5] ? "true" : "false");
  j += ",\"gamesPwhl\":" + String(gameCountPWHL);
  j += ",\"spNba\":" + String(cfgSportNBA ? "true" : "false");
  j += ",\"favNba\":\"" + String(cfgFavTeamNBA) + "\"";
  j += ",\"liveNba\":" + String(cfgLiveOnlyNBA ? "true" : "false");
  j += ",\"showStNba\":" + String(standUser[3] ? "true" : "false");
  j += ",\"gamesNba\":" + String(gameCountNBA);
  j += ",\"spCfl\":" + String(cfgSportCFL ? "true" : "false");
  j += ",\"favCfl\":\"" + String(cfgFavTeamCFL) + "\"";
  j += ",\"liveCfl\":" + String(cfgLiveOnlyCFL ? "true" : "false");
  j += ",\"showStCfl\":" + String(standUser[6] ? "true" : "false");
  j += ",\"altAhl\":\"" + String(cfgAltAHL) + "\",\"altAhlAv\":\"";
  { bool first = true; for (const AhlLogo& l : AHL_ALT_LOGOS) { if (!first) j += ","; first = false; j += l.abbr; } }
  j += "\"";
  j += ",\"altCfl\":\"" + String(cfgAltCFL) + "\"";
  j += ",\"altCflAv\":\"";
  { bool first = true; for (int i = 0; i < (int)CFL_LOGO_COUNT; i++) if (CFL_LOGOS[i].alt != CFL_LOGOS[i].data) { if (!first) j += ","; first = false; j += CFL_LOGOS[i].abbr; } }
  j += "\"";
  j += ",\"gamesCfl\":" + String(gameCountCFL);
  j += ",\"spEpl\":" + String(cfgSportEPL ? "true" : "false");
  j += ",\"favEpl\":\"" + String(cfgFavTeamEPL) + "\"";
  j += ",\"liveEpl\":" + String(cfgLiveOnlyEPL ? "true" : "false");
  j += ",\"showStEpl\":" + String(standUser[7] ? "true" : "false");
  j += ",\"gamesEpl\":" + String(gameCountEPL);
  j += ",\"spAhl\":" + String(cfgSportAHL ? "true" : "false");
  j += ",\"favAhl\":\"" + String(cfgFavTeamAHL) + "\"";
  j += ",\"liveAhl\":" + String(cfgLiveOnlyAHL ? "true" : "false");
  j += ",\"showStAhl\":" + String(standUser[8] ? "true" : "false");
  j += ",\"gamesAhl\":" + String(gameCountAHL);
  j += ",\"spQm\":" + String(cfgSportLHJMQ ? "true" : "false");
  j += ",\"favQm\":\"" + String(cfgFavTeamLHJMQ) + "\"";
  j += ",\"liveQm\":" + String(cfgLiveOnlyLHJMQ ? "true" : "false");
  j += ",\"showStQm\":" + String(standUser[9] ? "true" : "false");
  j += ",\"gamesQm\":" + String(gameCountLHJMQ);
  j += ",\"spNcaa\":" + String(cfgSportNCAA ? "true" : "false");
  for (int k = 0; k < 7; k++) j += ",\"favNc" + String(k) + "\":\"" + String(cfgFavNCAA[k]) + "\"";
  j += ",\"liveNcaa\":" + String(cfgLiveOnlyNCAA ? "true" : "false");
  j += ",\"favOnly\":" + String(cfgFavOnly);
  j += ",\"showStNcaa\":" + String(standUser[4] ? "true" : "false");
  j += ",\"cfAcc\":" + String(cfgNcaaConf[0] ? "true" : "false");
  j += ",\"cfB12\":" + String(cfgNcaaConf[1] ? "true" : "false");
  j += ",\"cfB10\":" + String(cfgNcaaConf[2] ? "true" : "false");
  j += ",\"cfSec\":" + String(cfgNcaaConf[3] ? "true" : "false");
  j += ",\"cfP12\":" + String(cfgNcaaConf[4] ? "true" : "false");
  j += ",\"cfHors\":" + String(cfgNcaaHors ? "true" : "false");
  j += ",\"gamesNcaa\":" + String(gameCountNCAA);
  { // matchs EN DIRECT par sport (tuiles de la page Sports), ordre 0 NHL 1 MLB 2 NFL 3 NBA 4 NCAA 5 PWHL 6 CFL 7 EPL 8 AHL
    int lv[NSPORT] = {0};
    for (int i = 0; i < gameCountNHL; i++)  if (gamesNHL[i].state == 1)  lv[0]++;
    for (int i = 0; i < gameCount; i++)     if (games[i].state == 1)     lv[1]++;
    for (int i = 0; i < gameCountNFL; i++)  if (gamesNFL[i].state == 1)  lv[2]++;
    for (int i = 0; i < gameCountNBA; i++)  if (gamesNBA[i].state == 1)  lv[3]++;
    for (int i = 0; i < gameCountNCAA; i++) if (gamesNCAA[i].state == 1) lv[4]++;
    for (int i = 0; i < gameCountPWHL; i++) if (gamesPWHL[i].state == 1) lv[5]++;
    for (int i = 0; i < gameCountCFL; i++)  if (gamesCFL[i].state == 1)  lv[6]++;
    for (int i = 0; i < gameCountEPL; i++)  if (gamesEPL[i].state == 1)  lv[7]++;
    for (int i = 0; i < gameCountAHL; i++)  if (gamesAHL[i].state == 1)  lv[8]++;
    for (int i = 0; i < gameCountLHJMQ; i++) if (gamesLHJMQ[i].state == 1) lv[9]++;
    j += ",\"liveN\":[";
    for (int k = 0; k < NSPORT; k++) j += (k ? "," : "") + String(lv[k]);
    j += "]"; }
  {
    char pl[64] = "", cy[40] = ""; bool au = true; int st = 0;
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      strncpy(pl, wxPlace, sizeof(pl) - 1); strncpy(cy, cfgWxCity, sizeof(cy) - 1);
      au = wxLocIsAuto; st = wxStat;
      xSemaphoreGive(dataMutex);
    }
    j += ",\"wxPlace\":\"" + wxJsonEsc(pl) + "\"";
    j += ",\"wxCity\":\"" + wxJsonEsc(cy) + "\"";
    j += ",\"wxAuto\":" + String(au ? "true" : "false");
    j += ",\"wxStat\":" + String(st);
  }
  j += "}";
  server.send(200, "application/json", j);
}

// ---- Tuiles de matchs (page d'accueil) ----
// Un objet par match des sports actifs : s sport (0 NHL, 1 MLB, 2 NFL, 3 NBA, 4 NCAA, 5 PWHL, 6 CFL, 7 EPL, 8 AHL),
// a/h abreviations, ka/kh cles MLB (id), as/hs pointage, st etat (0 a venir, 1 direct, 2 final),
// p periode/manche, c chrono, t heure, f drapeaux (1 prol., 2 tirs de barrage, 4 entracte/mi-temps,
// 8 haut de manche, 16 reporte).
static void gjAdd(String& j, int s, const char* a, const char* h, int as, int hs, int st, int p, const char* c, const char* t, int f) {
  char b[160];
  snprintf(b, sizeof(b), "%s{\"s\":%d,\"a\":\"%s\",\"h\":\"%s\",\"as\":%d,\"hs\":%d,\"st\":%d,\"p\":%d,\"c\":\"%s\",\"t\":\"%s\",\"f\":%d",
           j.length() > 8 ? "," : "", s, a, h, as, hs, st, p, c, t, f);
  j += b;
}
static void gjESPN(String& j, int s, const GameESPN* g, int n) {
  for (int i = 0; i < n; i++)
    { gjAdd(j, s, g[i].awayAbbr, g[i].homeAbbr, g[i].awayScore, g[i].homeScore, g[i].state, g[i].period, g[i].clockStr, g[i].timeStr,
            (g[i].wasOT ? 1 : 0) | (g[i].halftime ? 4 : 0)); j += "}"; }
}
void handleGames() {
  if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(300)) != pdTRUE) { server.send(503, "text/plain", "occupe"); return; }
  String j; j.reserve(12000);
  j = "{\"g\":[";
  if (cfgSportNHL) for (int i = 0; i < gameCountNHL; i++) {
    const GameNHL& g = gamesNHL[i];
    gjAdd(j, 0, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, g.period, g.clockStr, g.timeStr,
          (g.wasOT ? 1 : 0) | (g.wasSO ? 2 : 0) | (g.intermission ? 4 : 0)); j += "}";
  }
  if (cfgSportMLB) for (int i = 0; i < gameCount; i++) {
    const Game& g = games[i];
    gjAdd(j, 1, mlbAbbrById(g.awayId), mlbAbbrById(g.homeId), g.awayScore, g.homeScore, g.state, g.inning, "", g.timeStr,
          (g.topInning ? 8 : 0) | (g.delayState == 4 ? 16 : 0));
    j += ",\"ka\":\"" + String(g.awayId) + "\",\"kh\":\"" + String(g.homeId) + "\"}";
  }
  if (cfgSportNFL)  gjESPN(j, 2, gamesNFL, gameCountNFL);
  if (cfgSportNBA)  gjESPN(j, 3, gamesNBA, gameCountNBA);
  if (cfgSportNCAA) for (int i = 0; i < gameCountNCAA; i++) {   // 9.2.1 : + nom du bowl (bw)
    const GameNCAA& g = gamesNCAA[i];
    gjAdd(j, 4, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, g.period, g.clockStr, g.timeStr,
          (g.wasOT ? 1 : 0) | (g.halftime ? 4 : 0));
    const char* bw = ncaaNoteFor(g.awayAbbr, g.homeAbbr);
    if (bw[0]) { j += ",\"bw\":\""; j += bw; j += "\""; }
    j += "}";
  }
  if (cfgSportPWHL) for (int i = 0; i < gameCountPWHL; i++) {
    const GamePWHL& g = gamesPWHL[i];
    gjAdd(j, 5, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, g.period, "", g.timeStr,
          (g.wasOT ? 1 : 0) | (g.wasSO ? 2 : 0) | (g.intermission ? 4 : 0)); j += "}";
  }
  if (cfgSportCFL)  gjESPN(j, 6, gamesCFL, gameCountCFL);
  if (cfgSportEPL)  gjESPN(j, 7, gamesEPL, gameCountEPL);
  if (cfgSportAHL) for (int i = 0; i < gameCountAHL; i++) {
    const GamePWHL& g = gamesAHL[i];
    gjAdd(j, 8, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, g.period, "", g.timeStr,
          (g.wasOT ? 1 : 0) | (g.wasSO ? 2 : 0) | (g.intermission ? 4 : 0)); j += "}";
  }
  if (cfgSportLHJMQ) for (int i = 0; i < gameCountLHJMQ; i++) {
    const GamePWHL& g = gamesLHJMQ[i];
    gjAdd(j, 9, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, g.period, "", g.timeStr,
          (g.wasOT ? 1 : 0) | (g.wasSO ? 2 : 0) | (g.intermission ? 4 : 0)); j += "}";
  }
  // 4.2.0 : prochaine journee des ligues actives (section "Matchs a venir", non cliquable) ; 6.1.0 : meme si elles jouent aujourd'hui.
  // d = date locale, n = jours d'ici la (1 = demain), t = heure locale ; MLB : abreviations + ids (ka / kh).
  j += "],\"u\":[";
  bool firstU = true;
  time_t tnow = time(nullptr);
  struct tm tn; localtime_r(&tnow, &tn);
  long today = nflDaysFromCivil(tn.tm_year + 1900, tn.tm_mon + 1, tn.tm_mday);
  for (int k = 0; k < NSPORT; k++) {
    const UpDay& d = upDay[k];
    if (!sportOn(k) || d.n == 0) continue;
    struct tm t0; localtime_r(&d.g[0].start, &t0);
    char b[96];
    snprintf(b, sizeof(b), "%s{\"s\":%d,\"n\":%ld,\"d\":\"%04d-%02d-%02d\",\"g\":[", firstU ? "" : ",", k,
             nflDaysFromCivil(t0.tm_year + 1900, t0.tm_mon + 1, t0.tm_mday) - today, t0.tm_year + 1900, t0.tm_mon + 1, t0.tm_mday);
    j += b; firstU = false;
    for (int i = 0; i < d.n; i++) {
      struct tm lt; localtime_r(&d.g[i].start, &lt);
      const char* a = k == 1 ? mlbAbbrById(atoi(d.g[i].a)) : d.g[i].a;
      const char* h = k == 1 ? mlbAbbrById(atoi(d.g[i].h)) : d.g[i].h;
      snprintf(b, sizeof(b), "%s{\"a\":\"%s\",\"h\":\"%s\",\"t\":\"%02d:%02d\"", i ? "," : "", a, h, lt.tm_hour, lt.tm_min);
      j += b;
      if (k == 1) j += ",\"ka\":\"" + String(d.g[i].a) + "\",\"kh\":\"" + String(d.g[i].h) + "\"";
      if (k == 4) j += ",\"c\":[" + String(ncaaTeamConf(a)) + "," + String(ncaaTeamConf(h)) + "]";   // 9.2.0 : conferences (-1 = hors Power 5)
      if (k == 4 && ncaaNoteFor(a, h)[0]) { j += ",\"bw\":\""; j += ncaaNoteFor(a, h); j += "\""; }   // 9.2.1 : nom du bowl
      j += "}";
    }
    j += "]}";
  }
  bool fo = forceOn; int fs = forceSp; String fa = forceA, fh = forceH;
  xSemaphoreGive(dataMutex);
  j += "],\"force\":";
  j += fo ? ("\"" + String(fs) + "|" + fa + "|" + fh + "\"") : String("\"\"");
  j += "}";
  server.send(200, "application/json", j);
}

// Liste des logos alternatifs recue de la web UI ("WSH,CAR") -> ",WSH,CAR," ; on ne garde que les
// equipes qui ont vraiment un logo alternatif (sport 0 = LNH, 6 = CFL, 8 = AHL). Construite a cote puis copiee.
static void setAltList(String in, int sport, char* dst, size_t cap) {
  char out[140] = ",";
  in.toUpperCase();
  int p = 0;
  while (p < (int)in.length()) {
    int c = in.indexOf(',', p); if (c < 0) c = in.length();
    String ab = in.substring(p, c); ab.trim();
    p = c + 1;
    if (ab.length() < 2 || ab.length() > 3) continue;
    bool ok = sport == 0  ? nhlAltLogoByAbbrev(ab.c_str()) != nullptr
            : sport == 8  ? ahlAltLogoByAbbrev(ab.c_str()) != nullptr
            : sport == 10 ? nhlRemixLogoByAbbrev(ab.c_str()) != nullptr   // 10 = Hometown remix LNH
                          : cflLogoByAbbrev(ab.c_str(), true) != cflLogoByAbbrev(ab.c_str(), false);
    if (!ok || altListHas(out, ab.c_str()) || strlen(out) + ab.length() + 2 > cap) continue;
    strcat(out, ab.c_str()); strcat(out, ",");
  }
  strncpy(dst, out, cap - 1); dst[cap - 1] = 0;
}

// Logo d'une equipe tel qu'il est sur le panneau : 1 octet largeur, 1 octet hauteur, puis les pixels
// RGB565 (petit-boutiste). /api/logo?s=<sport>&a=<abreviation, ou id MLB>
void handleLogo() {
  int s = server.arg("s").toInt();
  String a = server.arg("a");
  const uint16_t* px = nullptr; int w = 20, h = 20;
  switch (s) {
    case 0:   // alt=1 / alt=0 : force le logo alternatif / normal (vignettes "Logos alternatifs")
      if (!server.hasArg("alt")) px = nhlLogoForDisplay(a.c_str());
      else {   // alt=1 alternatif, alt=2 Hometown remix, alt=0 regulier
        String m = server.arg("alt");
        if (m == "1") px = nhlAltLogoByAbbrev(a.c_str()); else if (m == "2") px = nhlRemixLogoByAbbrev(a.c_str());
        if (!px) px = nhlLogoByAbbrev(a.c_str());
      }
      w = NHL_LOGO_W; h = NHL_LOGO_H; break;
    case 1: px = mlbLogoById(a.toInt()); w = MLB_LOGO_W; h = MLB_LOGO_H; break;
    case 2: px = nflLogoByAbbrev(a.c_str()); break;
    case 3: px = nbaLogoByAbbrev(a.c_str()); break;
    case 4: px = ncaaLogo(a.c_str()); break;
    case 5: px = pwhlLogoByAbbrev(a.c_str()); break;
    case 6: px = cflLogoByAbbrev(a.c_str(), server.hasArg("alt") ? server.arg("alt") == "1" : altListHas(cfgAltCFL, a.c_str())); break;
    case 7: px = eplLogoByAbbrev(a.c_str()); break;
    case 8: px = !server.hasArg("alt") ? ahlLogo(a.c_str()) : server.arg("alt") == "1" ? ahlAltLogoByAbbrev(a.c_str()) : ahlLogoByAbbrev(a.c_str()); break;
    case 9: px = lhjmqLogoByAbbrev(a.c_str()); break;
  }
  if (!px) { server.send(404, "text/plain", "aucun logo"); return; }
  static uint8_t buf[2 + 28 * 28 * 2];
  buf[0] = w; buf[1] = h;
  for (int i = 0; i < w * h; i++) { uint16_t v = pgm_read_word(&px[i]); buf[2 + 2 * i] = v & 0xFF; buf[3 + 2 * i] = v >> 8; }
  server.sendHeader("Cache-Control", "max-age=3600");
  server.send_P(200, "application/octet-stream", (PGM_P)buf, 2 + w * h * 2);
}

// Apercu du tableau sur la page d'accueil : l'image affichee, RGB565 petit-boutiste, W x 32 (5.1.0).
void handleFrame() {
  if (!dma || !dma->frame()) { server.send(404, "text/plain", "-"); return; }
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/octet-stream", (PGM_P)dma->frame(), W * H * 2);
}

// Clic sur une tuile : /api/show?s=<sport>&a=<visiteur>&h=<local> (MLB : ids).
// Le match passe tout de suite au panneau 1 et y reste UNE etape (cfgRotationSec), puis la rotation reprend.
void handleShow() {
  int s = server.arg("s").toInt();
  String a = server.arg("a"), h = server.arg("h");
  if (s < 0 || s >= NSPORT || a.length() == 0 || a.length() > 5 || h.length() == 0 || h.length() > 5) { server.send(400, "text/plain", "parametres"); return; }
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool prevOn = forceOn; int8_t prevSp = forceSp; char pa[6], ph[6];
  strcpy(pa, forceA); strcpy(ph, forceH);
  forceOn = true; forceSp = s;
  strcpy(forceA, a.c_str()); strcpy(forceH, h.c_str());
  bool found = forcedIdx() >= 0;
  if (found) {
    lastRotate = millis();   // une etape complete a partir du clic
    dirty = true;
  } else {                   // match disparu entre-temps : on ne touche a rien
    forceOn = prevOn; forceSp = prevSp; strcpy(forceA, pa); strcpy(forceH, ph);
  }
  xSemaphoreGive(dataMutex);
  if (!found) { server.send(404, "text/plain", "match introuvable"); return; }
  logAdd("Page web : match " + a + " @ " + h + " au panneau 1");
  server.send(200, "text/plain", "ok");
}

void handleSet() {
  // Tout le bloc sous dataMutex : les favoris/toggles et les buildRotation*() touchent
  // les memes donnees (games*[], rotList*[]) que netTask reecrit pendant un fetch.
  bool renamed = false, panelsChanged = false;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  if (server.hasArg("name")) {      // nom du tableau sur le reseau
    String nm = cleanBoardName(server.arg("name"));
    if (nm.length() && nm != cfgName) { nm.toCharArray(cfgName, sizeof(cfgName)); renamed = true; }
  }
  if (server.hasArg("panels")) {    // nombre de panneaux : enregistre puis redemarrage
    int p = server.arg("panels").toInt();
    if (p >= PANELS_MIN && p <= PANELS_MAX && p != cfgPanels) { cfgPanels = p; panFailWant = 0; panelsChanged = true; }
  }
  if (server.hasArg("bright")) { cfgBright = constrain(server.arg("bright").toInt(), 5, 255); applyLive(); }
  if (server.hasArg("speed"))  { cfgRotationSec = constrain(server.arg("speed").toInt(), 3, 30); }
  if (server.hasArg("fav"))    { cfgFavTeam = server.arg("fav").toInt(); buildRotation(); }
  if (server.hasArg("liveMlb")) { cfgLiveOnlyMLB = server.arg("liveMlb").toInt() == 1; buildRotation(); }
  if (server.hasArg("liveNhl")) { cfgLiveOnlyNHL = server.arg("liveNhl").toInt() == 1; buildRotationNHL(); }
  if (server.hasArg("screen")) {   // allumer a la main annule l'extinction de la cedule jusqu'a la prochaine plage
    cfgScreenOn = server.arg("screen").toInt() == 1;
    if (cfgScreenOn) schedBlank = false;
    dirty = true;
  }
  if (server.hasArg("schOn"))   { cfgSchedOn = server.arg("schOn").toInt() == 1; schedReset = true; }
  if (server.hasArg("schDays")) { cfgSchedDays = server.arg("schDays").toInt() & 0x7F; schedReset = true; }
  if (server.hasArg("schOff"))  { int m = server.arg("schOff").toInt(); if (m >= 0 && m < 1440 && m % 30 == 0) cfgSchedOff = m; schedReset = true; }
  if (server.hasArg("schOnT"))  { int m = server.arg("schOnT").toInt(); if (m >= 0 && m < 1440 && m % 30 == 0) cfgSchedOnT = m; schedReset = true; }
  if (server.hasArg("wxforce")) { cfgForceWeather = server.arg("wxforce").toInt() == 1; dirty = true; }
  if (server.hasArg("scroll"))  { cfgScroll = server.arg("scroll").toInt() == 1; dirty = true; }
  if (server.hasArg("sspd"))    { cfgScrollSpd = constrain(server.arg("sspd").toInt(), 10, 60); }
  if (server.hasArg("tvd"))     { cfgTvDelay = constrain(server.arg("tvd").toInt(), 0, 120); }
  if (server.hasArg("wxmode"))  { cfgWxMode = server.arg("wxmode").toInt() ? 1 : 0; dirty = true; }
  if (server.hasArg("wxomin"))  { cfgWxOvrMin = constrain(server.arg("wxomin").toInt(), 5, 120);
                                 if (wxOvrOn && !wxOvrForever) wxOvrUntil = millis() + cfgWxOvrMin * 60000UL; }
  if (server.hasArg("wxovr"))   { int v = server.arg("wxovr").toInt();   // 0 eteint, 1 pour la duree, 2 jusqu'a desactivation
                                 wxOvrOn = v > 0; wxOvrForever = v == 2; wxOvrUntil = millis() + cfgWxOvrMin * 60000UL; dirty = true; }
  if (server.hasArg("wildcard")) { cfgWildCard = server.arg("wildcard").toInt() == 1; dirty = true; }
  if (server.hasArg("wcNhl")) { cfgWildCardNHL = server.arg("wcNhl").toInt() == 1; dirty = true; }
  if (server.hasArg("showStMlb")) { standUser[1] = server.arg("showStMlb").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("showStNhl")) { standUser[0] = server.arg("showStNhl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("showStNfl")) { standUser[2] = server.arg("showStNfl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("spNfl")) { cfgSportNFL = server.arg("spNfl").toInt() == 1; dirty = true; if (cfgSportNFL) { lastFetchNFL = millis() - FETCH_MS_SLOW - 1; lastStandNFL = millis() - STAND_MS - 1; } }
  if (server.hasArg("liveNfl")) { cfgLiveOnlyNFL = server.arg("liveNfl").toInt() == 1; buildRotationNFL(); dirty = true; }
  if (server.hasArg("favNfl")) {
    String fk = server.arg("favNfl");
    fk.toUpperCase();
    fk.toCharArray(cfgFavTeamNFL, sizeof(cfgFavTeamNFL));
    buildRotationNFL();
  }
  if (server.hasArg("lang")) { cfgLang = server.arg("lang").toInt() == 1 ? 1 : 0; dirty = true; }
  if (server.hasArg("spMlb")) { cfgSportMLB = server.arg("spMlb").toInt() == 1; dirty = true; if (cfgSportMLB) { lastFetch = millis() - FETCH_MS_SLOW - 1; lastStand = millis() - STAND_MS - 1; } }
  if (server.hasArg("spNhl")) { cfgSportNHL = server.arg("spNhl").toInt() == 1; dirty = true; if (cfgSportNHL) { lastFetchNHL = millis() - FETCH_MS_SLOW - 1; lastStandNHL = millis() - STAND_MS - 1; } }
  if (server.hasArg("altNhl")) { setAltList(server.arg("altNhl"), 0, cfgAltNHL, sizeof(cfgAltNHL)); dirty = true; }
  if (server.hasArg("remixNhl")) { setAltList(server.arg("remixNhl"), 10, cfgRemixNHL, sizeof(cfgRemixNHL)); dirty = true; }
  if (server.hasArg("favNhl")) {
    String fn = server.arg("favNhl");
    fn.toUpperCase();
    fn.toCharArray(cfgFavTeamNHL, sizeof(cfgFavTeamNHL));
    buildRotationNHL();
  }
  if (server.hasArg("wideNhl")) { cfgWideNHL = server.arg("wideNhl").toInt() == 1; dirty = true; }
  if (server.hasArg("goalAnim")) { cfgGoalAnimNHL = server.arg("goalAnim").toInt() == 1; }
  if (server.hasArg("tdAnim"))   { cfgGoalAnimNFL = server.arg("tdAnim").toInt() == 1; }
  if (server.hasArg("winAnim")) { cfgWinAnim = server.arg("winAnim").toInt() == 1; }
  if (server.hasArg("testGoal") && server.arg("testGoal").toInt() == 3) {   // "Tester" victoire : 1er sport avec un favori (sinon LNH MTL)
    const char* favs[NSPORT] = {cfgFavTeamNHL, "", cfgFavTeamNFL, cfgFavTeamNBA, "", cfgFavTeamPWHL, cfgFavTeamCFL, cfgFavTeamEPL, cfgFavTeamAHL, cfgFavTeamLHJMQ};
    char mlb[6]; snprintf(mlb, sizeof(mlb), "%d", cfgFavTeam); if (cfgFavTeam > 0) favs[1] = mlb;
    int sp = 0; while (sp < NSPORT && !favs[sp][0]) sp++;
    if (sp == NSPORT) { sp = 0; favs[0] = "MTL"; }
    strncpy(goalReq.abbr, favs[sp], sizeof(goalReq.abbr) - 1); goalReq.abbr[sizeof(goalReq.abbr) - 1] = 0;
    snprintf(goalReq.score, sizeof(goalReq.score), "%s 4 - 3", sp == 1 ? mlbAbbrById(cfgFavTeam) : goalReq.abbr);
    strcpy(goalReq.who, "FINAL");
    goalReq.sport = sp; goalReq.kind = 2; goalReq.pending = true;
    logAdd(String("Test animation victoire ") + goalReq.abbr);
  } else if (server.hasArg("testGoal")) {   // bouton "Tester" de la web UI : 0 = LNH, 1 = NFL touche, 2 = NFL placement (equipe favorite, sinon une equipe par defaut)
    int t = server.arg("testGoal").toInt();
    const char* fav = (t == 0) ? cfgFavTeamNHL : cfgFavTeamNFL;
    strncpy(goalReq.abbr, fav[0] ? fav : (t == 0 ? "MTL" : "KC"), 4); goalReq.abbr[4] = 0;
    goalReq.sport = (t == 0) ? 0 : 1; goalReq.kind = (t == 2) ? 1 : 0;
    // Marqueur et pointage fictifs ; en NFL le marqueur vide affiche le surnom de l'equipe.
    if (t == 0) { strcpy(goalReq.who, T("A. JOUEUR (12)", "A. PLAYER (12)")); snprintf(goalReq.score, sizeof(goalReq.score), "%s 3 - 2", goalReq.abbr); }
    else { goalReq.who[0] = 0; snprintf(goalReq.score, sizeof(goalReq.score), "%s 21 - 14   Q3 4:12", goalReq.abbr); }
    goalReq.pending = true;
    logAdd(String("Test animation ") + (t == 0 ? "LNH " : "NFL ") + goalReq.abbr);
  }
  if (server.hasArg("rkCfp")) { cfgRankCFP = server.arg("rkCfp").toInt() == 1; logAdd(String("ClassementNCAA: toggle -> ") + (cfgRankCFP ? "cfp" : "ap")); if (cfgSportNCAA) rankForceNCAA = true; }   // retelecharge le classement
  if (server.hasArg("spPwhl")) { cfgSportPWHL = server.arg("spPwhl").toInt() == 1; dirty = true; if (cfgSportPWHL) { lastFetchPWHL = millis() - FETCH_MS_SLOW - 1; lastStandPWHL = millis() - STAND_MS - 1; } }
  if (server.hasArg("showStPwhl")) { standUser[5] = server.arg("showStPwhl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("livePwhl")) { cfgLiveOnlyPWHL = server.arg("livePwhl").toInt() == 1; buildRotationPWHL(); }
  if (server.hasArg("favPwhl")) {
    String fw = server.arg("favPwhl");
    fw.toUpperCase();
    fw.toCharArray(cfgFavTeamPWHL, sizeof(cfgFavTeamPWHL));
    buildRotationPWHL();
  }
  if (server.hasArg("spAhl")) { cfgSportAHL = server.arg("spAhl").toInt() == 1; dirty = true; if (cfgSportAHL) { lastFetchAHL = millis() - FETCH_MS_SLOW - 1; lastStandAHL = millis() - STAND_MS - 1; } }
  if (server.hasArg("showStAhl")) { standUser[8] = server.arg("showStAhl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("liveAhl")) { cfgLiveOnlyAHL = server.arg("liveAhl").toInt() == 1; buildRotationAHL(); }
  if (server.hasArg("favAhl")) {
    String fa = server.arg("favAhl");
    fa.toUpperCase();
    fa.toCharArray(cfgFavTeamAHL, sizeof(cfgFavTeamAHL));
    buildRotationAHL();
  }
  if (server.hasArg("spQm")) { cfgSportLHJMQ = server.arg("spQm").toInt() == 1; dirty = true; if (cfgSportLHJMQ) { lastFetchLHJMQ = millis() - FETCH_MS_SLOW - 1; lastStandLHJMQ = millis() - STAND_MS - 1; } }
  if (server.hasArg("showStQm")) { standUser[9] = server.arg("showStQm").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("liveQm")) { cfgLiveOnlyLHJMQ = server.arg("liveQm").toInt() == 1; buildRotationLHJMQ(); }
  if (server.hasArg("favQm")) {
    String fa = server.arg("favQm");
    fa.toUpperCase();
    fa.toCharArray(cfgFavTeamLHJMQ, sizeof(cfgFavTeamLHJMQ));
    buildRotationLHJMQ();
  }
  if (server.hasArg("spNba")) { cfgSportNBA = server.arg("spNba").toInt() == 1; dirty = true; if (cfgSportNBA) { lastFetchNBA = millis() - FETCH_MS_SLOW - 1; lastStandNBA = millis() - STAND_MS - 1; } }
  if (server.hasArg("liveNba")) { cfgLiveOnlyNBA = server.arg("liveNba").toInt() == 1; buildRotationNBA(); }
  if (server.hasArg("showStNba")) { standUser[3] = server.arg("showStNba").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("favNba")) {
    String fb = server.arg("favNba");
    fb.toUpperCase();
    fb.toCharArray(cfgFavTeamNBA, sizeof(cfgFavTeamNBA));
    buildRotationNBA();
  }
  if (server.hasArg("spCfl")) { cfgSportCFL = server.arg("spCfl").toInt() == 1; dirty = true; if (cfgSportCFL) { lastFetchCFL = millis() - FETCH_MS_SLOW - 1; lastStandCFL = millis() - STAND_MS - 1; } }
  if (server.hasArg("liveCfl")) { cfgLiveOnlyCFL = server.arg("liveCfl").toInt() == 1; buildRotationCFL(); }
  if (server.hasArg("showStCfl")) { standUser[6] = server.arg("showStCfl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("altAhl")) { setAltList(server.arg("altAhl"), 8, cfgAltAHL, sizeof(cfgAltAHL)); dirty = true; }
  if (server.hasArg("altCfl")) { setAltList(server.arg("altCfl"), 6, cfgAltCFL, sizeof(cfgAltCFL)); dirty = true; }
  if (server.hasArg("favCfl")) {
    String fc = server.arg("favCfl");
    fc.toUpperCase();
    fc.toCharArray(cfgFavTeamCFL, sizeof(cfgFavTeamCFL));
    buildRotationCFL();
  }
  if (server.hasArg("spEpl")) { cfgSportEPL = server.arg("spEpl").toInt() == 1; dirty = true; if (cfgSportEPL) { lastFetchEPL = millis() - FETCH_MS_SLOW - 1; lastStandEPL = millis() - STAND_MS - 1; } }
  if (server.hasArg("liveEpl")) { cfgLiveOnlyEPL = server.arg("liveEpl").toInt() == 1; buildRotationEPL(); }
  if (server.hasArg("showStEpl")) { standUser[7] = server.arg("showStEpl").toInt() == 1; applyFavOnly(); dirty = true; }
  if (server.hasArg("favEpl")) {
    String fe = server.arg("favEpl");
    fe.toUpperCase();
    fe.toCharArray(cfgFavTeamEPL, sizeof(cfgFavTeamEPL));
    buildRotationEPL();
  }
  if (server.hasArg("spNcaa")) { cfgSportNCAA = server.arg("spNcaa").toInt() == 1; dirty = true; if (cfgSportNCAA) { lastFetchNCAA = millis() - FETCH_MS_SLOW - 1; lastStandNCAA = millis() - STAND_MS - 1; } }
  if (server.hasArg("favOnly")) { cfgFavOnly = server.arg("favOnly").toInt() & 0x3FF; rebuildAllRot(); }
  if (server.hasArg("liveNcaa")) { cfgLiveOnlyNCAA = server.arg("liveNcaa").toInt() == 1; buildRotationNCAA(); }
  if (server.hasArg("showStNcaa")) { standUser[4] = server.arg("showStNcaa").toInt() == 1; applyFavOnly(); buildRotationNCAA(); if (cfgSportNCAA) lastFetchNCAA = millis() - FETCH_MS_SLOW - 1; }
  {
    static const char* const cfKeys[5] = {"cfAcc", "cfB12", "cfB10", "cfSec", "cfP12"};
    bool confChanged = false;
    for (int i = 0; i < 5; i++)
      if (server.hasArg(cfKeys[i])) { cfgNcaaConf[i] = server.arg(cfKeys[i]).toInt() == 1; confChanged = true; }
    if (server.hasArg("cfHors")) { cfgNcaaHors = server.arg("cfHors").toInt() == 1; confChanged = true; }
    if (confChanged) { buildRotationNCAA(); dirty = true; if (cfgSportNCAA) lastFetchNCAA = millis() - FETCH_MS_SLOW - 1; }   // refetch pour appliquer le filtre
  }
  for (int k = 0; k < 7; k++) {
    char key[8]; snprintf(key, sizeof(key), "favNc%d", k);
    if (!server.hasArg(key)) continue;
    String fn = server.arg(key);
    fn.toUpperCase();
    fn.toCharArray(cfgFavNCAA[k], 6);
    buildRotationNCAA();
    if (cfgSportNCAA) lastFetchNCAA = millis() - FETCH_MS_SLOW - 1;   // sa conference n'est peut-etre pas encore telechargee
  }
  // Panneaux ou un sport n'est pas permis : inexistants, ou celui de la meteo.
  int pinOk = ((1 << cfgPanels) - 1) & ~(cfgForceWeather ? 1 << (cfgPanels - 1) : 0);
  for (int k = 0; k < NSPORT; k++) {    // epingler un sport : pm0..pm8 = panneaux coches (bit 0 = panneau 1), 0 = rotation
    char key[6]; snprintf(key, sizeof(key), "pm%d", k);
    if (!server.hasArg(key)) continue;
    int m = server.arg(key).toInt() & pinOk;
    for (int o = 0; o < NSPORT; o++) if (o != k) cfgPin[o] &= ~m;   // un seul sport par panneau : l'autre sport le perd
    cfgPin[k] = m;
  }
  if (server.hasArg("tord")) {   // ordre des tuiles de la page Sports : 9 chiffres, chaque sport une fois (ex. 102345678)
    String t = server.arg("tord");
    uint8_t o[NSPORT]; int seen = 0;
    if (t.length() == NSPORT) for (int k = 0; k < NSPORT; k++) { o[k] = t[k] - '0'; if (o[k] < NSPORT) seen |= 1 << o[k]; }
    if (seen == (1 << NSPORT) - 1) memcpy(cfgTileOrd, o, sizeof(o));
  }
  // Meteo activee ou moins de panneaux : un sport epingle sur un panneau devenu indisponible retourne dans la rotation.
  pinOk = ((1 << cfgPanels) - 1) & ~(cfgForceWeather ? 1 << (cfgPanels - 1) : 0);
  for (int k = 0; k < NSPORT; k++) cfgPin[k] &= pinOk;
  if (server.hasArg("wxCity")) {   // ville de la meteo ("" = automatique par IP)
    String c = server.arg("wxCity");
    c.trim();
    c.toCharArray(cfgWxCity, sizeof(cfgWxCity));   // tronque a 39 caracteres (dataMutex deja pris en haut de handleSet)
    wxCityDirty = true;
    wxStat = 1;                                    // "recherche..."
    lastWx = millis() - WX_MS - 1;                 // netTask re-resout a son prochain passage (~1 s)
  }
  dirty = true;
  xSemaphoreGive(dataMutex);
  // Sauvegarde NVS differee (voir flushCfg). Les boutons "Tester" et "Afficher l'adresse" ne changent aucun reglage.
  if (!server.hasArg("testGoal") && !server.hasArg("ident")) { cfgSaveAt = millis(); cfgSavePending = true; }
  if (renamed) { boardRename(); identShow(8000); }        // confirmation au tableau : sa nouvelle adresse
  if (server.hasArg("ident")) identShow(10000);
  server.send(200, "text/plain", "ok");
  if (panelsChanged) {
    logAdd("Panneaux: " + String(cfgPanels) + " -> redemarrage");
    flushCfg();
    delay(500);
    cleanRestart();
  }
}

// Redemarrage voulu : quitte d'abord le WiFi proprement, pour que le routeur sache tout de
// suite que le tableau part. Sans ca, apres une mise a jour, le routeur pouvait encore croire
// le tableau connecte et refuser sa reconnexion -> portail "scoreboard-setup" au redemarrage.
void cleanRestart() {
  if (WiFi.status() == WL_CONNECTED) { WiFi.disconnect(false); delay(400); }
  ESP.restart();
}

// ====================== WIFI : identifiants NVS ======================
void loadWifi() {
  prefs.begin("scoreboard", true);
  staSsid = prefs.getString("wssid", WIFI_SSID);   // defaut = 1er flash
  staPass = prefs.getString("wpass", WIFI_PASS);
  prefs.end();
}
void saveWifi(const String& s, const String& p) {
  prefs.begin("scoreboard", false);
  prefs.putString("wssid", s);
  prefs.putString("wpass", p);
  prefs.end();
}
void clearWifi() {
  // Ecrit des chaines vides (pas remove) pour forcer le portail au reboot.
  prefs.begin("scoreboard", false);
  prefs.putString("wssid", "");
  prefs.putString("wpass", "");
  prefs.end();
}

// ====================== WIFI : connexion STA ======================
void bootWifiAnim();   // ecran de demarrage (defini plus bas)

// ====================== DNS PUBLIC, DHCP CONSERVE ======================
// Impose 1.1.1.1 (principal) et 8.8.8.8 (secours) SANS toucher a l'adresse IP : le
// DHCP reste actif, le bail est renouvele normalement et le tableau suit un changement
// de routeur ou de plage d'adresses. Le DNS fourni par le DHCP (routeur, Pi-hole...)
// est garde en 3e position : sur un reseau qui bloque les DNS publics, la resolution
// de noms continue de fonctionner.
// A chaque bail (connexion, reconnexion, renouvellement) le DHCP reecrit son propre
// DNS, sans prevenir : cette fonction est donc rappelee a chaque tour de netTask et ne
// fait rien si 1.1.1.1 est deja en place. Renvoie true si elle a du le (re)mettre.
bool ensurePublicDns() {
  esp_netif_t* nif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (!nif) return false;
  const uint32_t want1 = (uint32_t)IPAddress(1, 1, 1, 1), want2 = (uint32_t)IPAddress(8, 8, 8, 8);
  esp_netif_dns_info_t cur = {};
  if (esp_netif_get_dns_info(nif, ESP_NETIF_DNS_MAIN, &cur) != ESP_OK) return false;
  uint32_t curMain = (cur.ip.type == ESP_IPADDR_TYPE_V4) ? cur.ip.u_addr.ip4.addr : 0;
  if (curMain == want1) return false;                 // deja en place

  esp_netif_dns_info_t d = {};
  d.ip.type = ESP_IPADDR_TYPE_V4;
  d.ip.u_addr.ip4.addr = want1;
  bool ok = esp_netif_set_dns_info(nif, ESP_NETIF_DNS_MAIN, &d) == ESP_OK;
  d.ip.u_addr.ip4.addr = want2;
  ok = (esp_netif_set_dns_info(nif, ESP_NETIF_DNS_BACKUP, &d) == ESP_OK) && ok;
  bool kept = false;
  if (curMain != 0 && curMain != want2) {             // DNS du DHCP : garde en dernier recours
    d.ip.u_addr.ip4.addr = curMain;
    kept = esp_netif_set_dns_info(nif, ESP_NETIF_DNS_FALLBACK, &d) == ESP_OK;
  }
  logAdd("DNS 1.1.1.1 / 8.8.8.8 : " + String(ok ? "ok" : "echec") +
         (kept ? ", DNS du reseau " + IPAddress(curMain).toString() + " garde en secours" : String("")));
  return true;
}
// Raison du dernier decrochage WiFi (codes de l'ESP32 : 15 = poignee de main expiree,
// 201 = reseau introuvable, 202 = mot de passe refuse...), notee dans le journal.
volatile uint8_t staLastReason = 0;
static void watchStaReason() {
  static bool on = false;
  if (on) return;
  on = true;
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { staLastReason = info.wifi_sta_disconnected.reason; },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}
static String staReasonTxt() { return staLastReason ? " (raison " + String(staLastReason) + ")" : String(""); }

bool connectSTA() {
  loadWifi();
  if (staSsid.length() == 0) return false;       // vide -> portail
  watchStaReason();
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfgName);
  WiFi.setAutoReconnect(true);   // explicite : se reconnecte seul si le routeur redemarre en cours de route
  Serial.printf("Connexion a \"%s\" ", staSsid.c_str());
  unsigned long t0 = millis();
  bool ok = false;
  // 2 essais avant le portail : le 1er echoue parfois juste apres un redemarrage
  // (le routeur n'a pas encore oublie l'ancienne connexion du tableau).
  for (int essai = 1; essai <= 2 && !ok; essai++) {
    staLastReason = 0;
    if (essai == 2) { WiFi.disconnect(false); delay(1000); }
    WiFi.begin(staSsid.c_str(), staPass.c_str());
    unsigned long t1 = millis();
    while (WiFi.status() != WL_CONNECTED &&
           millis() - t1 < (unsigned long)WIFI_CONNECT_TIMEOUT_S * 1000) {
      delay(300); Serial.print(".");
      bootWifiAnim();   // logo WiFi blanc anime pendant la recherche
    }
    ok = WiFi.status() == WL_CONNECTED;
    if (!ok) logAdd("WiFi \"" + staSsid + "\": essai " + String(essai) + " echoue" + staReasonTxt());
  }
  Serial.println();
  logAdd("WiFi \"" + staSsid + "\": " + (ok ? "connecte" : "echec") +
         " en " + String(millis() - t0) + "ms");

  if (ok) {
    // Liaison instable constatee sur un 2e tableau (signal -30 dBm mais 25 % de paquets perdus,
    // ping ~1 s) : pas de mise en veille du modem (le tableau ne repond qu'aux balises du routeur
    // sinon) et puissance d'emission moderee (moins de chutes de tension pendant l'emission).
    WiFi.setSleep(false);
    WiFi.setTxPower(WIFI_POWER_15dBm);
    logAdd("WiFi: canal " + String(WiFi.channel()) + ", point d'acces " + WiFi.BSSIDstr() +
           ", RSSI " + String(WiFi.RSSI()) + " dBm, veille off, emission 15 dBm");
    // Force un DNS public (Cloudflare + Google) au lieu du DNS fourni par
    // le DHCP (souvent Pi-hole), qui echouait de facon repetee et bornee
    // a ~120s sur certains hotes API. On garde l'IP, la
    // passerelle et le masque DHCP intacts : seul le DNS change.
    // Le DHCP reste ACTIF (voir ensurePublicDns) : plus de WiFi.config(), qui figeait
    // l'adresse IP en statique (bail jamais renouvele -> conflit d'adresse possible).
    ensurePublicDns();
  }
  return ok;
}

// ====================== PORTAIL CAPTIF ======================
void portalShowPanel() {
  dma->fillScreen(0);
  dma->setTextSize(1);
  dma->setTextColor(C(239, 159, 39));
  dma->setCursor(2, 1);  dma->print("Config WiFi");
  dma->setTextColor(C(255, 255, 255));
  dma->setCursor(2, 12); dma->print(AP_NAME);
  dma->setTextColor(C(150, 150, 150));
  dma->setCursor(2, 23); dma->print("192.168.4.1");
  dma->show();
}

unsigned long portalUseAt = 0;   // derniere utilisation de la page du portail (0 = jamais)
void handlePortalRoot() { portalUseAt = millis(); server.send_P(200, "text/html", PORTAL_HTML); }

// Journal (aussi servi en mode portail : on y voit pourquoi la connexion a echoue).
void handleLogs() {
  // Copie sous mutex puis envoi hors mutex : netTask peut decaler logBuf a tout moment.
  static char logCopy[EV_MAX + LOG_MAX + 64];
  if (logMutex) xSemaphoreTake(logMutex, portMAX_DELAY);
  size_t p = 0;
  if (evLen) {
    p = snprintf(logCopy, 64, "===== Journal des buts =====\n");
    memcpy(logCopy + p, evBuf, evLen); p += evLen;
    p += snprintf(logCopy + p, 64, "===== Journal =====\n");
  }
  memcpy(logCopy + p, logBuf, logLen + 1);
  if (logMutex) xSemaphoreGive(logMutex);
  server.send(200, "text/plain", logCopy);
}

void handleScan() {
  portalUseAt = millis();
  int n = WiFi.scanNetworks();
  String j = "[";
  for (int i = 0; i < n; i++) {
    if (i) j += ",";
    String ss = WiFi.SSID(i);
    ss.replace("\\", "\\\\");
    ss.replace("\"", "\\\"");
    j += "{\"ssid\":\"" + ss + "\",\"rssi\":" + String(WiFi.RSSI(i));
    j += ",\"enc\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1) + "}";
  }
  j += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

void handleSave() {
  String s = server.arg("ssid");
  String p = server.arg("pass");
  if (s.length() == 0) { server.send(400, "text/plain", "SSID requis"); return; }
  saveWifi(s, p);
  logAdd("WiFi enregistre: \"" + s + "\". Redemarrage.");
  server.send(200, "text/plain",
              "Enregistre. Le tableau redemarre et se connecte a " + s + ".");
  delay(800);
  ESP.restart();
}

// Capture toutes les autres requetes -> declenche le popup "se connecter au reseau"
void handleCaptiveRedirect() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

void startConfigPortal() {
  apMode = true;
  // connectSTA() a active setAutoReconnect(true) puis a echoue : sans ceci le
  // STA continue de chercher le reseau enregistre en arriere-plan (scan de
  // tous les canaux) pendant que le portail tourne. Sur l'ESP32 l'AP suit le
  // canal du STA : chaque scan sort la radio du canal de l'AP et le telephone
  // perd des paquets (portail qui ne charge pas). On coupe donc la recherche
  // ici ; portalRetrySaved() retente le reseau connu seulement quand personne
  // n'est connecte au portail.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false);
  WiFi.mode(WIFI_AP_STA);   // AP_STA (et non AP seul) pour que le scan fonctionne
  bool secured = (strlen(AP_PASS) >= 8);
  WiFi.softAP(AP_NAME, secured ? AP_PASS : nullptr);
  delay(300);
  IPAddress ip = WiFi.softAPIP();        // 192.168.4.1
  dnsServer.start(53, "*", ip);          // tout domaine -> portail

  Serial.println("=== PORTAIL DE CONFIG WIFI ===");
  Serial.printf("Reseau   : %s\n", AP_NAME);
  Serial.printf("Mot passe: %s\n", secured ? AP_PASS : "(ouvert)");
  Serial.print ("Adresse  : http://"); Serial.println(ip);

  portalShowPanel();

  server.on("/", handlePortalRoot);
  server.on("/scan", handleScan);
  server.on("/save", handleSave);
  server.on("/api/logs", handleLogs);
  server.onNotFound(handleCaptiveRedirect);
  server.begin();
}

// Portail actif MAIS un reseau est deja enregistre : c'est presque toujours
// une panne de courant. L'ESP32 redemarre en quelques secondes, le routeur
// en 1-3 minutes -> les 18 s de connectSTA() expiraient avant que le reseau
// existe, et on restait coince en portail pour toujours (d'ou le
// debrancher/rebrancher). On retente donc le reseau connu toutes les 30 s ;
// des que ca connecte -> redemarrage propre en mode normal (le portail et
// ses scans s'arretent). Pas de tentative pendant qu'un telephone est
// connecte au portail : la recherche du routeur change de canal et
// couperait la page de config. Reseau jamais configure (SSID vide) : portail
// seulement, comme avant.
void portalRetrySaved() {
  static bool trying = false;
  static unsigned long tryStart = 0, lastTry = 0;
  if (staSsid.length() == 0) return;

  if (WiFi.status() == WL_CONNECTED) {
    logAdd("Portail: reseau \"" + staSsid + "\" revenu -> redemarrage en mode normal");
    delay(300);
    cleanRestart();
  }
  if (trying) {
    if (millis() - tryStart >= 15000) {          // echec de cette tentative
      trying = false;
      lastTry = millis();
      logAdd("Portail: reseau \"" + staSsid + "\" toujours absent" + staReasonTxt());
      WiFi.disconnect(false);                     // arrete la recherche STA, le portail (AP) reste actif
    }
    return;
  }
  // Quelqu'un remplit la page du portail : on ne change pas de canal sous ses pieds. Un telephone
  // simplement branche au portail (il s'y rebranche tout seul) ne bloque plus les essais.
  if (WiFi.softAPgetStationNum() > 0 && portalUseAt && millis() - portalUseAt < 120000) return;
  if (millis() - lastTry < 30000) return;
  trying = true;
  tryStart = millis();
  staLastReason = 0;
  WiFi.begin(staSsid.c_str(), staPass.c_str());
}
