// ============================================================
//  t9_matchs_a_venir.ino - Matchs a venir (version 4.2.0, comme le tableau Pi 1.5.2 a 1.5.5, sans diffuseur).
//  1) Prochain match de l'equipe favorite d'une ligue quand elle ne joue pas aujourd'hui (tuile au tableau).
//  2) Prochaine journee (apres aujourd'hui) de chaque ligue allumee, meme si elle joue aujourd'hui
//     (section "Matchs a venir" de la page web ; 6.1.0, comme le tableau Pi 1.5.9).
//  Lectures dans netTask : une seule a la fois, au plus une toutes les 20 s, 3 h apres un succes,
//  15 min apres un echec ; jamais avant que les matchs du jour de la ligue aient ete lus.
// ============================================================
// Sources : LNH api-web.nhle.com (club-schedule-season, schedule) ; MLB statsapi (une plage de ~200 jours) ;
// ESPN (NFL, NBA, NCAA, EPL) : horaire de l'equipe (saison + series) et scoreboard jour par jour puis
// mois par mois ; LPHF : scorebar HockeyTech sur 200 jours (meme cle que les matchs du jour) ;
// LCF : rounds.json deja lu par fetchGamesCFL() (upFromCfl, aucun telechargement de plus).

#define UP_OK_MS    (3UL * 3600UL * 1000UL)   // 3 h apres une lecture reussie
#define UP_RETRY_MS (15UL * 60UL * 1000UL)    // 15 min apres un echec
#define UP_GAP_MS   20000UL                   // ecart minimal entre deux lectures (toutes ligues)
#define UP_SCAN_MAX 12                        // ESPN : 7 jours (0-6) puis 6 mois (7-12)

static unsigned long upFavAt[NSPORT], upDayAt[NSPORT], upFavTry[NSPORT], upDayTry[NSPORT];
static bool upFavOk[NSPORT], upDayOk[NSPORT];
static long upFavDay[NSPORT], upDayDay[NSPORT];   // jour local de la derniere lecture reussie
static uint8_t upScan[NSPORT];
static unsigned long upLastNet = 0;
static int upRot = 0;
static char upEplId[24][2][6];                    // EPL : abreviation -> id ESPN (l'abreviation donne HTTP 400)
static int upEplIds = 0;

// "2026-12-05T00:10Z", "2026-12-05T00:10:00Z", "2026-11-22T21:50:00-05:00" -> epoch UTC (0 si illisible).
static time_t upIso(const char* s) {
  if (!s || strlen(s) < 16) return 0;
  long t = nflDaysFromCivil(atoi(s), atoi(s + 5), atoi(s + 8)) * 86400L + atoi(s + 11) * 3600L + atoi(s + 14) * 60L;
  const char* p = s + 16;
  if (*p == ':') { t += atoi(p + 1); p += 3; }
  while (*p == '.' || isdigit((uint8_t)*p)) p++;
  if ((*p == '+' || *p == '-') && strlen(p) >= 6) {
    long o = atoi(p + 1) * 3600L + atoi(p + 4) * 60L;
    t += (*p == '+') ? -o : o;
  }
  return (time_t)t;
}
// Jour local (fuseau du tableau, heure d'ete comprise) d'un instant.
static long upLocalDay(time_t t) {
  struct tm lt; localtime_r(&t, &lt);
  return nflDaysFromCivil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

// Les matchs du jour de la ligue k ont ete lus (appele par netTask apres chaque lecture reussie).
void markDayRead(int k) {
  struct tm sd;
  if (k >= 0 && k < NSPORT && getSportDay(sd)) dayReadDay[k] = nflDaysFromCivil(sd.tm_year + 1900, sd.tm_mon + 1, sd.tm_mday);
}

int upGameCount(int k) {
  switch (k) {
    case 0: return gameCountNHL;  case 1: return gameCount;     case 2: return gameCountNFL;  case 3: return gameCountNBA;
    case 4: return gameCountNCAA; case 5: return gameCountPWHL; case 6: return gameCountCFL;  case 7: return gameCountEPL;
    case 8: return gameCountAHL;  case 9: return gameCountLHJMQ;
  }
  return 0;
}

// Equipe favorite de la ligue k (MLB : id en texte ; NCAA : 1er favori actif SANS match aujourd'hui).
// plays = elle joue aujourd'hui. Faux si aucun favori. A appeler avec dataMutex.
static bool upFavFor(int k, char* team, bool& plays) {
  plays = false; team[0] = 0;
  switch (k) {
    case 0: strlcpy(team, cfgFavTeamNHL, 6);  plays = favIdxNHL >= 0;  break;
    case 1: if (cfgFavTeam) snprintf(team, 6, "%d", cfgFavTeam); plays = favIdx >= 0; break;
    case 2: strlcpy(team, cfgFavTeamNFL, 6);  plays = favIdxNFL >= 0;  break;
    case 3: strlcpy(team, cfgFavTeamNBA, 6);  plays = favIdxNBA >= 0;  break;
    case 4: break;                                              // NCAA : un prochain match par favori (nextNcaa, upNcaaStep)
    case 5: strlcpy(team, cfgFavTeamPWHL, 6); plays = favIdxPWHL >= 0; break;
    case 6: strlcpy(team, cfgFavTeamCFL, 6);  plays = favIdxCFL >= 0;  break;
    case 7: strlcpy(team, cfgFavTeamEPL, 6);  plays = favIdxEPL >= 0;  break;
    case 8: strlcpy(team, cfgFavTeamAHL, 6);  plays = favIdxAHL >= 0;  break;
    case 9: strlcpy(team, cfgFavTeamLHJMQ, 6); plays = favIdxLHJMQ >= 0; break;
  }
  return team[0] != 0;
}

// Tuile "prochain match" a montrer pour la ligue k (favori choisi, pas de match aujourd'hui, prochain match connu).
// NCAA (5.0.2) : favoris actifs sans match aujourd'hui dont le prochain match est connu (out = leurs numeros).
int ncaaLaterList(int* out) {
  int n = 0; time_t now = time(nullptr);
  for (int f = 0; f < 7; f++)
    if (ncaaFavActive(f) && favListNCAA[f] < 0 && nextNcaa[f].start > now && strcmp(nextNcaa[f].team, cfgFavNCAA[f]) == 0) out[n++] = f;
  return n;
}
bool favLaterOn(int k) {
  if (k == 4) { int L[7]; return ncaaLaterList(L) > 0; }
  if (k < 0 || k >= NSPORT || nextFav[k].start <= time(nullptr)) return false;
  char team[6]; bool plays;
  return upFavFor(k, team, plays) && !plays && strcmp(team, nextFav[k].team) == 0;
}
// La tuile occupe-t-elle le panneau principal maintenant ? Avec d'autres choses a montrer (matchs, classement),
// une etape de rotation sur deux.
bool favLaterNow(int k, bool hasOther) {
  return favLaterOn(k) && (!hasOther || (combinedStandRot & 1));
}

// ---- accumulation des resultats ----
static void upBest(time_t& best, time_t st, time_t now) { if (st > now && (best == 0 || st < best)) best = st; }
static void upCollect(UpDay& d, long& bestDay, long today, time_t st, const char* a, const char* h) {
  if (!st || !a || !h) return;
  long day = upLocalDay(st);
  if (day <= today) return;
  if (bestDay == 0 || day < bestDay) { bestDay = day; d.n = 0; }
  if (day != bestDay || d.n >= UP_MAX) return;
  UpGame& g = d.g[d.n++];
  g.start = st; strlcpy(g.a, a, sizeof(g.a)); strlcpy(g.h, h, sizeof(g.h));
}
// Tri par heure (insertion : au plus UP_MAX matchs).
static void upSort(UpDay& d) {
  for (int i = 1; i < d.n; i++) { UpGame x = d.g[i]; int j = i - 1; while (j >= 0 && d.g[j].start > x.start) { d.g[j + 1] = d.g[j]; j--; } d.g[j + 1] = x; }
}
static void upStoreFav(int k, const char* team, time_t st) {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  strlcpy(nextFav[k].team, team, sizeof(nextFav[k].team)); nextFav[k].start = st; dirty = true;
  xSemaphoreGive(dataMutex);
}
static void upStoreDay(int k, UpDay& d) {
  upSort(d);
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  upDay[k] = d;
  xSemaphoreGive(dataMutex);
}

// Telechargement + JSON filtre (PSRAM). Refuse si la PSRAM n'a pas un bloc assez grand.
static bool upGet(const char* tag, const char* host, const String& url, int cap, JsonDocument& filter, JsonDocument& doc) {
  if ((int)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < cap + 300000) { logAdd(String(tag) + ": PSRAM insuffisante, plus tard"); return false; }
  int len = 0;
  uint8_t* buf = httpsDownload(tag, host, url, cap, len, 30000);
  if (!buf) return false;
  DeserializationError err = deserializeJson(doc, (char*)buf, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(30));
  free(buf);
  if (err) { logAdd(String(tag) + ": JSON " + String(err.c_str())); return false; }
  return true;
}

// Numero de jour (meme compte que nflDaysFromCivil) -> AAAA-MM-JJ ou AAAAMMJJ.
static void upDateStr(long day, char* out, size_t n, bool dash) {
  time_t t = (time_t)day * 86400L + 12 * 3600L;
  struct tm g; gmtime_r(&t, &g);
  snprintf(out, n, dash ? "%04d-%02d-%02d" : "%04d%02d%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
}

static const char* const UP_ESPN[NSPORT] = {"", "", "football/nfl", "basketball/nba", "football/college-football", "", "", "soccer/eng.1", "", ""};

// ---------------------------------------------------------------- prochain match du favori
static bool upFavNHL(const char* ab, time_t& best) {
  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);
  int y0 = (lt.tm_mon + 1 >= 7) ? lt.tm_year + 1900 : lt.tm_year + 1899;   // saison en cours, puis la suivante
  JsonDocument filter;
  filter["games"][0]["startTimeUTC"] = true;
  filter["games"][0]["gameState"] = true;
  for (int s = 0; s < 2 && !best; s++) {
    String url = "https://api-web.nhle.com/v1/club-schedule-season/" + String(ab) + "/" + String(y0 + s) + String(y0 + s + 1);
    JsonDocument doc(&psramAllocator);
    if (!upGet("ProchainNHL", "api-web.nhle.com", url, 400000, filter, doc)) return s > 0;   // saison suivante pas publiee : pas une erreur
    for (JsonObject g : doc["games"].as<JsonArray>()) {
      const char* st = g["gameState"] | "";
      if (strcmp(st, "FUT") == 0 || strcmp(st, "PRE") == 0) upBest(best, upIso(g["startTimeUTC"] | ""), now);
    }
  }
  return true;
}

static bool upFavMLB(const char* id, time_t& best) {
  time_t now = time(nullptr);
  long today = upLocalDay(now);
  char d0[12], d1[12]; upDateStr(today, d0, sizeof(d0), true); upDateStr(today + 200, d1, sizeof(d1), true);
  String url = "https://statsapi.mlb.com/api/v1/schedule?sportId=1&teamId=" + String(id) + "&startDate=" + d0 + "&endDate=" + d1 +
               "&gameType=R,F,D,L,W&fields=dates,games,gameDate,status,abstractGameState";
  JsonDocument filter;
  filter["dates"][0]["games"][0]["gameDate"] = true;
  filter["dates"][0]["games"][0]["status"]["abstractGameState"] = true;
  JsonDocument doc(&psramAllocator);
  if (!upGet("ProchainMLB", "statsapi.mlb.com", url, 200000, filter, doc)) return false;
  for (JsonObject d : doc["dates"].as<JsonArray>())
    for (JsonObject g : d["games"].as<JsonArray>())
      if (strcmp(g["status"]["abstractGameState"] | "", "Preview") == 0) upBest(best, upIso(g["gameDate"] | ""), now);
  return true;
}

// EPL : id ESPN de l'equipe (liste des equipes, gardee en memoire).
static const char* upEplTeamId(const char* ab) {
  for (int i = 0; i < upEplIds; i++) if (strcmp(upEplId[i][0], ab) == 0) return upEplId[i][1];
  JsonDocument filter;
  JsonObject tf = filter["sports"][0]["leagues"][0]["teams"][0]["team"].to<JsonObject>();
  tf["id"] = true; tf["abbreviation"] = true;
  JsonDocument doc(&psramAllocator);
  if (!upGet("EquipesEPL", "site.api.espn.com", "https://site.api.espn.com/apis/site/v2/sports/soccer/eng.1/teams", 120000, filter, doc)) return nullptr;
  upEplIds = 0;
  for (JsonObject t : doc["sports"][0]["leagues"][0]["teams"].as<JsonArray>()) {
    if (upEplIds >= 24) break;
    strlcpy(upEplId[upEplIds][0], t["team"]["abbreviation"] | "", 6);
    strlcpy(upEplId[upEplIds][1], t["team"]["id"] | "", 6);
    upEplIds++;
  }
  for (int i = 0; i < upEplIds; i++) if (strcmp(upEplId[i][0], ab) == 0) return upEplId[i][1];
  return nullptr;
}

// ESPN : horaire de l'equipe, saison reguliere (seasontype=2) PUIS series / bowls (seasontype=3) ; soccer : fixture=true.
static bool upFavESPN(int k, const char* ab, time_t& best) {
  time_t now = time(nullptr);
  String team = ab; team.toLowerCase(); team.replace("&", "%26");   // NCAA : TA&M
  if (k == 7) { const char* id = upEplTeamId(ab); if (!id) return false; team = id; }
  JsonDocument filter;
  filter["events"][0]["date"] = true;
  filter["events"][0]["competitions"][0]["status"]["type"]["state"] = true;
  for (int st = 2; st <= 3; st++) {
    String url = "https://site.api.espn.com/apis/site/v2/sports/" + String(UP_ESPN[k]) + "/teams/" + team + "/schedule" +
                 (k == 7 ? String("?fixture=true") : "?seasontype=" + String(st));
    JsonDocument doc(&psramAllocator);
    if (!upGet("ProchainESPN", "site.api.espn.com", url, 1500000, filter, doc)) return false;
    for (JsonObject e : doc["events"].as<JsonArray>())
      if (strcmp(e["competitions"][0]["status"]["type"]["state"] | "pre", "pre") == 0) upBest(best, upIso(e["date"] | ""), now);
    if (k == 7) break;
  }
  return true;
}

// ---------------------------------------------------------------- prochaine journee de la ligue
static bool upDayNHL(UpDay& d) {
  long today = upLocalDay(time(nullptr)), bestDay = 0;
  char ds[12]; upDateStr(today + 1, ds, sizeof(ds), true);
  JsonDocument filter;
  JsonObject gf = filter["gameWeek"][0]["games"][0].to<JsonObject>();
  gf["startTimeUTC"] = true; gf["awayTeam"]["abbrev"] = true; gf["homeTeam"]["abbrev"] = true;
  filter["nextStartDate"] = true;
  for (int pass = 0; pass < 2 && !bestDay; pass++) {
    JsonDocument doc(&psramAllocator);
    if (!upGet("JourneeNHL", "api-web.nhle.com", "https://api-web.nhle.com/v1/schedule/" + String(ds), 300000, filter, doc)) return false;
    for (JsonObject w : doc["gameWeek"].as<JsonArray>())
      for (JsonObject g : w["games"].as<JsonArray>())
        upCollect(d, bestDay, today, upIso(g["startTimeUTC"] | ""), g["awayTeam"]["abbrev"] | "", g["homeTeam"]["abbrev"] | "");
    const char* nx = doc["nextStartDate"] | "";                 // semaine vide : la semaine du prochain match
    if (strlen(nx) < 10) break;
    strlcpy(ds, nx, 11);
  }
  return true;
}

static bool upDayMLB(UpDay& d) {
  long today = upLocalDay(time(nullptr)), bestDay = 0;
  char d0[12], d1[12]; upDateStr(today + 1, d0, sizeof(d0), true); upDateStr(today + 200, d1, sizeof(d1), true);
  String url = String("https://statsapi.mlb.com/api/v1/schedule?sportId=1&startDate=") + d0 + "&endDate=" + d1 +
               "&gameType=R,F,D,L,W&fields=dates,games,gameDate,teams,away,home,team,id";
  JsonDocument filter;
  JsonObject gf = filter["dates"][0]["games"][0].to<JsonObject>();
  gf["gameDate"] = true; gf["teams"]["away"]["team"]["id"] = true; gf["teams"]["home"]["team"]["id"] = true;
  JsonDocument doc(&psramAllocator);
  if (!upGet("JourneeMLB", "statsapi.mlb.com", url, 600000, filter, doc)) return false;
  for (JsonObject dt : doc["dates"].as<JsonArray>()) {
    for (JsonObject g : dt["games"].as<JsonArray>()) {
      char a[6], h[6];
      snprintf(a, sizeof(a), "%d", (int)(g["teams"]["away"]["team"]["id"] | 0));
      snprintf(h, sizeof(h), "%d", (int)(g["teams"]["home"]["team"]["id"] | 0));
      upCollect(d, bestDay, today, upIso(g["gameDate"] | ""), a, h);
    }
    if (bestDay && d.n) break;                                  // dates triees : la 1re journee suffit
  }
  return true;
}

// ESPN : UNE etape de recherche (jour today+1+scan, puis mois). Renvoie false si la lecture a echoue ;
// done = recherche terminee (journee trouvee, ou rien sur ~6 mois).
static bool upDayESPN(int k, UpDay& d, bool& done) {
  long today = upLocalDay(time(nullptr)), bestDay = 0;
  int sc = upScan[k];
  char q[12];
  if (sc < 7) upDateStr(today + 1 + sc, q, sizeof(q), false);
  else {                                                        // mois entier : AAAAMM
    upDateStr(today + 8, q, sizeof(q), false);
    int y = atoi(q) / 10000, m = (atoi(q) / 100) % 100 + (sc - 7);
    while (m > 12) { m -= 12; y++; }
    snprintf(q, sizeof(q), "%04d%02d", y, m);
  }
  String url = "https://site.api.espn.com/apis/site/v2/sports/" + String(UP_ESPN[k]) + "/scoreboard?dates=" + q +
               (k == 4 ? "&groups=80&limit=300" : "&limit=300");
  JsonDocument filter;
  JsonObject ef = filter["events"][0].to<JsonObject>();
  ef["date"] = true;
  JsonObject cf = ef["competitions"][0]["competitors"][0].to<JsonObject>();
  cf["homeAway"] = true; cf["team"]["abbreviation"] = true;
  if (k == 4) ef["competitions"][0]["notes"][0]["headline"] = true;   // nom du bowl
  JsonDocument doc(&psramAllocator);
  if (!upGet("JourneeESPN", "site.api.espn.com", url, sc < 7 ? 1000000 : 3500000, filter, doc)) { done = false; return false; }
  for (JsonObject e : doc["events"].as<JsonArray>()) {
    const char* a = nullptr; const char* h = nullptr;
    for (JsonObject c : e["competitions"][0]["competitors"].as<JsonArray>()) {
      if (strcmp(c["homeAway"] | "", "home") == 0) h = c["team"]["abbreviation"] | "";
      else a = c["team"]["abbreviation"] | "";
    }
    upCollect(d, bestDay, today, upIso(e["date"] | ""), a, h);
    if (k == 4) ncaaNoteSet(a, h, e["competitions"][0]["notes"]);
  }
  done = bestDay != 0 || sc >= UP_SCAN_MAX;
  upScan[k] = done ? 0 : sc + 1;
  return true;
}

// LPHF : scorebar sur 200 jours (statut "1" = a venir) -> prochain match du favori ET prochaine journee.
// 8.6.0 : AHL, meme lecture sur 21 jours (16 matchs par soir : 200 jours depasseraient 2 Mo).
// 9.3.0 : LHJMQ (lg 2), 21 jours comme l'AHL ; codes mis en majuscules.
static bool upPWHL(const char* fav, time_t& best, UpDay& d, int lg) {
  time_t now = time(nullptr);
  long today = upLocalDay(now), bestDay = 0;
  String url = "https://lscluster.hockeytech.com/feed/index.php?feed=modulekit&view=scorebar&key=";
  url += lg == 1 ? AHL_API_KEY : lg == 2 ? LHJMQ_API_KEY : PWHL_API_KEY;
  url += lg == 1 ? "&fmt=json&client_code=ahl&lang=en&numberofdaysback=0&numberofdaysahead=21"
       : lg == 2 ? "&fmt=json&client_code=lhjmq&lang=en&numberofdaysback=0&numberofdaysahead=21"
                 : "&fmt=json&client_code=pwhl&lang=en&numberofdaysback=0&numberofdaysahead=200";
  JsonDocument filter;
  JsonObject gf = filter["SiteKit"]["Scorebar"][0].to<JsonObject>();
  gf["GameDateISO8601"] = true; gf["HomeCode"] = true; gf["VisitorCode"] = true; gf["GameStatus"] = true;
  JsonDocument doc(&psramAllocator);
  if (!upGet(lg == 1 ? "ProchainAHL" : lg == 2 ? "ProchainLHJMQ" : "ProchainPWHL", "lscluster.hockeytech.com", url, 600000, filter, doc)) return false;
  for (JsonObject g : doc["SiteKit"]["Scorebar"].as<JsonArray>()) {
    int gs = atoi(g["GameStatus"] | "0");
    if (gs != 1 && gs != 0) continue;                           // en cours, termine, reporte
    time_t st = upIso(g["GameDateISO8601"] | "");
    char a[6], h[6];
    strlcpy(a, g["VisitorCode"] | "", sizeof(a)); strlcpy(h, g["HomeCode"] | "", sizeof(h));
    for (int c = 0; a[c]; c++) a[c] = toupper(a[c]);
    for (int c = 0; h[c]; c++) h[c] = toupper(h[c]);
    if (fav[0] && (strcmp(a, fav) == 0 || strcmp(h, fav) == 0)) upBest(best, st, now);
    upCollect(d, bestDay, today, st, a, h);
  }
  return true;
}

// LCF : appele par fetchGamesCFL() avec rounds.json deja lu (matchs non termines, non annules).
void upFromCfl(JsonArray rounds) {
  time_t now = time(nullptr), best = 0;
  long today = upLocalDay(now), bestDay = 0;
  UpDay d; d.n = 0;
  char fav[6]; strlcpy(fav, cfgFavTeamCFL, sizeof(fav));
  for (JsonObject rnd : rounds)
    for (JsonObject t : rnd["tournaments"].as<JsonArray>()) {
      if (t["isHidden"] | false) continue;
      String st = t["status"] | ""; st.toLowerCase();
      if (st.length() && st != "scheduled" && st != "pre" && st != "upcoming") continue;   // termine, annule, en cours
      const char* dt = t["date"] | "";
      if (strlen(dt) < 16) continue;
      char z[24]; strlcpy(z, dt, 17); strcat(z, "Z");          // l'heure de rounds.json est en UTC (voir fetchGamesCFL)
      time_t s = upIso(z);
      const char* a = t["awaySquad"]["shortName"] | ""; const char* h = t["homeSquad"]["shortName"] | "";
      if (fav[0] && (strcmp(a, fav) == 0 || strcmp(h, fav) == 0)) upBest(best, s, now);
      upCollect(d, bestDay, today, s, a, h);
    }
  upStoreFav(6, fav, best);
  upStoreDay(6, d);
  upFavDay[6] = upDayDay[6] = today;
}

// NCAA : prochain match de CHAQUE favori actif sans match aujourd'hui (une lecture au plus). true = une lecture faite.
static unsigned long upNcAt[7], upNcTry[7];
static bool upNcOk[7];
static long upNcDay[7];
static bool upNcaaStep(unsigned long now, time_t tnow, long today) {
  for (int f = 0; f < 7; f++) {
    char t[6];
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    bool act = ncaaFavActive(f) && favListNCAA[f] < 0;
    strlcpy(t, cfgFavNCAA[f], sizeof(t));
    bool ch = strcmp(t, nextNcaa[f].team) != 0;
    time_t kept = nextNcaa[f].start;
    if (!act || ch) { strlcpy(nextNcaa[f].team, t, sizeof(nextNcaa[f].team)); nextNcaa[f].start = 0; if (kept) dirty = true; }
    xSemaphoreGive(dataMutex);
    if (!act) continue;
    unsigned long g = upNcOk[f] ? 60000UL : UP_RETRY_MS;
    bool due = ch || (long)(now - upNcAt[f]) >= 0 || ((upNcDay[f] != today || (kept && kept <= tnow)) && now - upNcTry[f] >= g);
    if (!due) continue;
    time_t best = 0;
    bool ok = upFavESPN(4, t, best);
    upNcTry[f] = millis(); upNcOk[f] = ok;
    upNcAt[f] = millis() + (ok ? UP_OK_MS : UP_RETRY_MS);
    if (ok) {
      upNcDay[f] = today;
      xSemaphoreTake(dataMutex, portMAX_DELAY);
      strlcpy(nextNcaa[f].team, t, sizeof(nextNcaa[f].team)); nextNcaa[f].start = best; dirty = true;
      xSemaphoreGive(dataMutex);
    }
    logAdd("A venir NCAA " + String(t) + ": " + (ok ? (best ? "prochain match trouve" : "aucun prochain match") : "echec"));
    return true;
  }
  return false;
}

// ---------------------------------------------------------------- ordonnanceur (netTask, chaque seconde)
void upcomingStep(unsigned long now) {
  if (upLastNet && now - upLastNet < UP_GAP_MS) return;
  struct tm sd;
  if (!getSportDay(sd)) return;
  long sday = nflDaysFromCivil(sd.tm_year + 1900, sd.tm_mon + 1, sd.tm_mday);
  time_t tnow = time(nullptr);
  long today = upLocalDay(tnow);
  for (int i = 0; i < NSPORT; i++) {
    int k = (upRot + i) % NSPORT;
    if (!sportOn(k) || dayReadDay[k] != sday) continue;        // matchs du jour pas encore lus : on attend
    char team[6]; bool plays, has;
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    has = upFavFor(k, team, plays);
    bool favChanged = strcmp(team, nextFav[k].team) != 0;
    time_t kept = nextFav[k].start;
    if (!has || plays || favChanged) { strlcpy(nextFav[k].team, team, sizeof(nextFav[k].team)); nextFav[k].start = 0; if (kept) dirty = true; }
    bool upStale = upDay[k].n && upLocalDay(upDay[k].g[0].start) <= today;   // cette journee est arrivee : chercher la suivante
    xSemaphoreGive(dataMutex);
    if (k == 6) continue;                                       // LCF : calcule par fetchGamesCFL()
    if (k == 4 && upNcaaStep(now, tnow, today)) { upRot = (k + 1) % NSPORT; upLastNet = millis(); return; }
    unsigned long gF = upFavOk[k] ? 60000UL : UP_RETRY_MS, gD = upDayOk[k] ? 60000UL : UP_RETRY_MS;
    bool favDue = has && !plays &&
                  (favChanged || (long)(now - upFavAt[k]) >= 0 ||
                   ((upFavDay[k] != today || (kept && kept <= tnow)) && now - upFavTry[k] >= gF));
    bool dayDue = (long)(now - upDayAt[k]) >= 0 || ((upDayDay[k] != today || upStale) && now - upDayTry[k] >= gD);
    if (!favDue && !dayDue) continue;
    upRot = (k + 1) % NSPORT;
    size_t ps0 = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), in0 = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    bool ht = k == 5 || k == 8 || k == 9;                       // LPHF / AHL / LHJMQ : une lecture donne le favori ET la journee
    if (ht || favDue) {
      time_t best = 0; UpDay d; d.n = 0;
      bool ok = ht ? upPWHL(has && !plays ? team : "", best, d, k == 8 ? 1 : k == 9 ? 2 : 0)
              : (k == 0) ? upFavNHL(team, best) : (k == 1) ? upFavMLB(team, best) : upFavESPN(k, team, best);
      upFavTry[k] = millis(); upFavOk[k] = ok;
      upFavAt[k] = millis() + (ok ? UP_OK_MS : UP_RETRY_MS);
      if (ok) { upFavDay[k] = today; if (has && !plays) upStoreFav(k, team, best); }
      if (ht) {
        upDayTry[k] = millis(); upDayOk[k] = ok; upDayAt[k] = upFavAt[k];
        if (ok) { upDayDay[k] = today; upStoreDay(k, d); }
      }
      logAdd("A venir " + String(k) + " " + team + ": " + (ok ? (best ? "prochain match trouve" : "aucun prochain match") : "echec"));
    } else {
      UpDay d; d.n = 0; bool ok, done = true;
      if (k == 0) ok = upDayNHL(d);
      else if (k == 1) ok = upDayMLB(d);
      else ok = upDayESPN(k, d, done);
      upDayTry[k] = millis(); upDayOk[k] = ok;
      if (!ok)        upDayAt[k] = millis() + UP_RETRY_MS;
      else if (!done) upDayAt[k] = millis();                      // etape suivante de la recherche (dans 20 s)
      else { upDayAt[k] = millis() + UP_OK_MS; upDayDay[k] = today; upStoreDay(k, d); }
      if (ok && done) logAdd("A venir " + String(k) + ": " + String(d.n) + " matchs a la prochaine journee");
    }
    logAdd("A venir : PSRAM libre " + String(ps0) + " -> " + String(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)) +
           ", RAM interne " + String(in0) + " -> " + String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    upLastNet = millis();
    return;
  }
}
