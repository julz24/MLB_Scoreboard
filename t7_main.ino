// ============================================================
//  t7_main.ino - Demarrage : panneau, ecran de chargement, setup(), tache reseau (netTask), loop().
//  Onglet du croquis MLB_Scoreboard : l'IDE Arduino colle les onglets .ino a la
//  suite de MLB_Scoreboard.ino, par ordre alphabetique (t1, t2, ... t7).
// ============================================================

// ====================== SETUP ======================
// 5-6 panneaux impossibles a demarrer (memoire) : retour a 4, memorise. restart = l'allocation a deja
// echoue (memoire partiellement prise) -> on redemarre proprement a 4 panneaux.
void panelsFallback(bool restart) {
  logAdd("Panneaux: " + String(cfgPanels) + " impossibles (memoire) -> retour a 4");
  panFailWant = cfgPanels;
  cfgPanels = 4;
  prefs.begin("scoreboard", false);
  prefs.putUChar("panels", cfgPanels);
  prefs.putUChar("panFail", panFailWant);
  prefs.end();
  if (restart) { delay(200); cleanRestart(); }
}

void initPanel() {
  HUB75_I2S_CFG::i2s_pins _pins = {
    R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
    A_PIN, B_PIN, C_PIN, D_PIN, E_PIN, LAT_PIN, OE_PIN, CLK_PIN
  };
  // Image en RAM interne (DMA) : 64 px x panneaux x 8 bits de couleur x 2 octets x 16 paires de lignes,
  // soit 64 Ko pour 4 panneaux et 96 Ko pour 6. On garde PANEL_RAM_RESERVE libres pour le WiFi, le TLS
  // et le serveur web ; sinon (5-6 panneaux seulement) retour a 4.
  const size_t PANEL_RAM_RESERVE = 100 * 1024;
  size_t freeDma = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  size_t need = (size_t)PANEL_RES_X * cfgPanels * 8 * 2 * (PANEL_RES_Y / 2);
  logAdd("Panneaux: " + String(cfgPanels) + " demandes, image " + String(need / 1024) + " Ko, RAM DMA libre " + String(freeDma / 1024) + " Ko");
  if (cfgPanels > 4 && freeDma < need + PANEL_RAM_RESERVE) panelsFallback(false);
  W = PANEL_RES_X * cfgPanels;
  HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, cfgPanels, _pins);
  mxconfig.clkphase = false;
  mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_10M;   // 10MHz (etait 8M) : plus de bande passante pour 4 panneaux
  mxconfig.min_refresh_rate = 100;             // force >=100Hz -> supprime le scintillement permanent sur chaine longue
  mxconfig.latch_blanking = 2;                 // marge anti-ghosting a vitesse plus elevee
  mxconfig.double_buff = false;  // 4 panneaux : le double buffer mangeait trop de RAM interne (web UI lente, OTA impossible). Desactive.
  // mxconfig.driver = HUB75_I2S_CFG::FM6126A;  // si ecran noir
  hw = new MatrixPanel_I2S_DMA(mxconfig);
  bool panelOk = hw->begin();
  if (!panelOk && cfgPanels > 4) panelsFallback(true);   // redemarre a 4 panneaux
  hw->setBrightness8(cfgBright);
  hw->clearScreen();
  dma = new FrameCanvas(W, H);                 // ecran virtuel en PSRAM (anti-scintillement)
  dma->setTextWrap(false);                     // 7.1.0 : un texte qui depasse le bord droit (bande qui defile) ne revient pas au panneau 1
  logAdd(String("Ecran virtuel: ") + (dma->buffered() ? "PSRAM" : "indisponible, dessin direct"));
  Serial.println("\n========================================");
  Serial.printf("  Panneau begin(): %s\n", panelOk ? "OK" : "ECHEC");
  Serial.printf("  RAM interne libre: %d octets\n", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  Serial.printf("  Plus gros bloc interne: %d octets\n", heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  Serial.printf("  PSRAM libre: %d octets\n", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  Serial.println("========================================\n");
}


// ====================== ECRAN DE DEMARRAGE ======================
// 1) Logo TDS centre : lettres BLANCHES qui se remplissent de bleu pendant la recherche, tout BLEU une fois connecte.
// 2) "Chargement" : les logos NHL / MLB / NFL defilent de droite a gauche
//    pendant que les donnees se telechargent (tache separee, voir plus bas).
// === BOOT_ANIM_BEGIN ===
inline void bootPx(int x, int y, uint16_t c) {
  if (x < 0 || x >= W || y < 0 || y >= PANEL_RES_Y) return;
  hw->drawPixel(x, y, c);                           // direct sur les panneaux (tache de chargement, autre coeur)
}

// Logo TDS teinte (masque d'opacite, logos_tds_boot.h) ; les pixels vides sont effaces.
void drawTds(const uint8_t* m, int w, int h, int x0, int y0, uint8_t r, uint8_t g, uint8_t b) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      uint16_t a = pgm_read_byte(&m[y * w + x]);
      bootPx(x0 + x, y0 + y, a ? C(r * a / 255, g * a / 255, b * a / 255) : 0);
    }
}
// Ecran de connexion (7.1.0) : logo TDS seul, centre sur tous les panneaux. Pendant la recherche, les
// lettres blanches se remplissent du bleu du logo (#9ecaff) de gauche a droite en 4 etapes ; tout bleu une fois connecte.
void bootTdsDraw(int fill, bool connected) {
  const int x0 = (W - TDS_WIFI_W) / 2, y0 = (PANEL_RES_Y - TDS_WIFI_H) / 2;
  int edge = connected ? TDS_WIFI_W : TDS_WIFI_W * fill / 4;
  for (int y = 0; y < TDS_WIFI_H; y++)
    for (int x = 0; x < TDS_WIFI_W; x++) {
      uint16_t a = pgm_read_byte(&TDS_WIFI[y * TDS_WIFI_W + x]);
      bool blue = x < edge;
      bootPx(x0 + x, y0 + y, a ? C((blue ? 0x9e : 255) * a / 255, (blue ? 0xca : 255) * a / 255, 255 * a / 255) : 0);
    }
}
void bootWifiAnim() {                               // appelee ~ aux 300 ms pendant la connexion
  static uint8_t tick = 0;
  bootTdsDraw(tick++ % 5, false);                   // 0 (blanc) .. 4 (bleu) : recherche en cours
}
void bootWifiScreen(bool connected) {
  bootTdsDraw(0, connected);
}

// Une image du defilement. off = decalage en pixels (0..319, boucle sans saut :
// 320 = 5 logos x 64 px). Chaque logo de ligue (28 px de haut, voir
// logos_leagues_boot.h) est centre dans une case de 64 px (un panneau) ; seule
// la trainee de 2 px a droite de chaque logo est effacee, pas d'effacement
// complet -> pas de scintillement.
#define BOOT_PITCH 64
#define BOOT_STEP  2
#define BOOT_LOGOS 8
void bootAnimFrame(int off) {
  for (int i = 0; i < 14; i++) {                    // 14 cases : couvre 6 panneaux pour tout decalage 0..447
    int x0 = i * BOOT_PITCH - off;
    if (x0 + BOOT_PITCH <= 0 || x0 >= W) continue;
    const uint16_t* lg = NULL; int w = TDS_BOOT_W, h = TDS_BOOT_H;   // case 0 : logo TDS bleu
    switch (i % BOOT_LOGOS) {
      case 0:  break;
      case 1:  lg = LG_BOOT_NHL;  w = LG_BOOT_NHL_W;  h = LG_BOOT_NHL_H;  break;
      case 2:  lg = LG_BOOT_MLB;  w = LG_BOOT_MLB_W;  h = LG_BOOT_MLB_H;  break;
      case 3:  lg = LG_BOOT_NFL;  w = LG_BOOT_NFL_W;  h = LG_BOOT_NFL_H;  break;
      case 4:  lg = LG_BOOT_NBA;  w = LG_BOOT_NBA_W;  h = LG_BOOT_NBA_H;  break;
      case 5:  lg = LG_BOOT_PWHL; w = LG_BOOT_PWHL_W; h = LG_BOOT_PWHL_H; break;
      case 6:  lg = LOGO_CFL_LEAGUE; w = CFL_LEAGUE_W; h = CFL_LEAGUE_H; break;
      default: lg = LOGO_EPL_LEAGUE; w = EPL_LEAGUE_W; h = EPL_LEAGUE_H; break;
    }
    int xo = x0 + (BOOT_PITCH - w) / 2, yo = (PANEL_RES_Y - h) / 2;
    if (!lg) drawTds(TDS_BOOT, w, h, xo, yo, 0x9e, 0xca, 0xff);
    else
      for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
          bootPx(xo + x, yo + y, lg[y * w + x]);
    for (int y = 0; y < h; y++)                     // efface la trainee
      for (int x = 0; x < BOOT_STEP; x++)
        bootPx(xo + w + x, yo + y, 0);
  }
}
// === BOOT_ANIM_END ===

volatile bool bootAnimRun = false, bootAnimDone = true;
volatile int bootAnimCycles = 0;   // 7.1.0 : tours complets du defilement (2 au minimum avant l'affichage)
void bootAnimTask(void*) {
  int off = 0;
  while (bootAnimRun) {
    bootAnimFrame(off);
    off = (off + BOOT_STEP) % (BOOT_LOGOS * BOOT_PITCH);
    if (off == 0) bootAnimCycles++;
    vTaskDelay(pdMS_TO_TICKS(25));
  }
  bootAnimDone = true;
  vTaskDelete(NULL);
}
// Le panneau n'est dessine QUE par cette tache pendant le chargement (les
// fetch de setup() ne touchent pas a dma) ; bootAnimStop() attend sa fin
// avant que setup() dessine le premier ecran.
void bootAnimStart() {
  dma->fillScreen(0);
  dma->show(true);
  bootAnimRun = true; bootAnimDone = false; bootAnimCycles = 0;
  xTaskCreatePinnedToCore(bootAnimTask, "bootAnim", 4096, NULL, 1, NULL, 0);
}
void bootAnimStop() {
  unsigned long tw = millis();
  while (bootAnimCycles < 2 && millis() - tw < 30000) delay(20);   // 7.1.0 : deux tours complets des logos
  bootAnimRun = false;
  unsigned long t0 = millis();
  while (!bootAnimDone && millis() - t0 < 500) delay(5);
  dma->fillScreen(0);
  dma->show(true);                                  // efface ce que la tache a dessine directement
}

void setup() {
  fwActivateAtBoot();   // mise a jour refusee avant le redemarrage : activee ici, memoire encore vierge
  Serial.begin(115200);
  delay(300);
  dataMutex = xSemaphoreCreateMutex();
  logMutex  = xSemaphoreCreateMutex();
  logBoot();
  fwDiagBoot();   // refus de mise a jour d'avant le redemarrage, s'il y en a un
  loadCfg();
  initPanel();
  dma->fillScreen(0);
  dma->show(true);
  bootTdsDraw(0, false);   // logo TDS blanc : pas encore connecte
  unsigned long tBoot = millis();

  // Tente la connexion au reseau enregistre. Si echec -> portail de config.
  if (!connectSTA()) {
    bootWifiScreen(false);   // logo TDS blanc : non connecte
    delay(800);
    logAdd("Connexion impossible -> portail de configuration");
    startConfigPortal();
    return;   // on reste en mode AP ; loop() gere DNS + serveur
  }
  bootWifiScreen(true);    // logo TDS bleu : connecte
  delay(700);
  logAdd("[t+" + String(millis() - tBoot) + "ms] WiFi connecte, IP " + WiFi.localIP().toString());

  mdnsStart();   // http://<nom>.local + annonce du tableau aux autres tableaux du reseau
  configTzTime("EST5EDT,M3.2.0,M11.1.0", "pool.ntp.org", "time.nist.gov");

  server.on("/", []() { server.send_P(200, "text/html", PAGE_HTML); });
  server.on("/icon.svg", []() { server.sendHeader("Cache-Control", "max-age=86400"); server.send_P(200, "image/svg+xml", ICON_SVG); });
  server.on("/icon-m.svg", []() {   // icone pleine pour Android (cercle/carre) : fond plein, lettres dans la zone sure
    String s = FPSTR(ICON_SVG); s.replace(" rx=\"42\"", ""); s.replace("translate(16 76.65) scale(.83)", "translate(36 81.4) scale(.62)");
    server.sendHeader("Cache-Control", "max-age=86400"); server.send(200, "image/svg+xml", s); });
  server.on("/manifest.json", []() { server.send_P(200, "application/manifest+json", MANIFEST_JSON); });
  server.on("/api/state", handleState);
  server.on("/api/fw", handleFw);          // mise a jour depuis GitHub (t8_mise_a_jour.ino)
  server.on("/api/set", handleSet);
  server.on("/api/games", handleGames);   // tuiles de matchs de la page d'accueil
  server.on("/api/frame", handleFrame);   // apercu du tableau (accueil)
  server.on("/api/logo", handleLogo);     // logo d'une equipe (pixels du panneau) pour les tuiles
  server.on("/api/show", handleShow);     // clic sur une tuile : ce match au panneau 1 pour une etape
  server.on("/api/boards", handleBoards); // autres tableaux du reseau (decouverte mDNS)
  server.on("/api/logs", handleLogs);
  server.on("/api/reboot", []() { server.send(200, "text/plain", "reboot"); flushCfg(); delay(300); cleanRestart(); });
  server.on("/api/wifi_reset", []() {
    server.send(200, "text/plain", "ok, redemarrage en mode config...");
    logAdd("Reset WiFi demande depuis la web UI (differe)");
    wifiResetPending = true;
    wifiResetAt = millis() + 1000;   // laisse la reponse HTTP se terminer
  });
  ElegantOTA.begin(&server);
  // Pendant une mise a jour OTA : on suspend les fetchs (netTask) et le rendu
  // du panneau. Avec des matchs en direct, MLB + NHL se telechargent toutes
  // les 30 s (TLS, ~45 Ko de RAM interne chacun) pendant que le firmware
  // (~1.3 Mo) arrive - la radio WiFi et la RAM sont partagees, l'envoi
  // ralentit/echoue. Reactive a la fin (succes ou echec).
  ElegantOTA.setAutoReboot(false);   // redemarrage fait par loop() (cleanRestart), WiFi quitte proprement
  ElegantOTA.onStart([]() { otaActive = true; flushCfg(); logAdd("OTA: debut - fetchs et rendu suspendus"); });
  ElegantOTA.onEnd([](bool ok) {
    otaActive = false; dirty = true;
    logAdd(ok ? "OTA: termine avec succes" : "OTA: ECHEC - fetchs et rendu repris");
    if (ok) otaRebootAt = millis() + 2000;   // laisse la reponse HTTP partir
  });
  server.begin();

  bootAnimStart();          // logos des 5 ligues qui defilent pendant le chargement
  delay(1500);
  bool bootOkMlb = !cfgSportMLB || fetchGames();
  bool bootOkNhl = !cfgSportNHL || fetchGamesNHL();
  bool bootOkNfl = !cfgSportNFL || fetchGamesNFL();
  if (cfgSportMLB && bootOkMlb) markDayRead(1);
  if (cfgSportNHL && bootOkNhl) markDayRead(0);
  if (cfgSportNFL && bootOkNfl) markDayRead(2);
  lastFetch = millis();
  lastFetchNHL = millis() - 5000;   // decale du fetch MLB (evite 2 handshakes TLS au meme instant, a chaque cycle)
  lastFetchNFL = millis() - 10000;  // decale de MLB et NHL, meme raison
  // Echec au demarrage (WiFi faible) : netTask reessaie dans ~1 min au lieu de 15 (toujours decales).
  if (!bootOkMlb) lastFetch    = millis() - FETCH_MS_SLOW + FETCH_RETRY_MS;
  if (!bootOkNhl) lastFetchNHL = millis() - FETCH_MS_SLOW + FETCH_RETRY_MS + 5000;
  if (!bootOkNfl) lastFetchNFL = millis() - FETCH_MS_SLOW + FETCH_RETRY_MS + 10000;
  lastRotate = millis();
  // 1ere meteo faite depuis loop(), ~5s apres le debut de la boucle (une
  // fois le serveur web deja actif), pour ne jamais retarder le boot.
  lastWx = millis() - WX_MS + 5000;
  lastStand = millis() - STAND_MS + 10000;   // 1er fetch classements ~10s apres boot (decale de la meteo)
  lastStandNHL = millis() - STAND_MS + 15000; // decale un peu plus (evite de saturer le boot)
  lastStandNFL = millis() - STAND_MS + 20000; // encore decale (3e fetch de classement au boot)
  // Nouveaux sports : 1er fetch par netTask, decale (jamais 2 handshakes TLS en meme temps),
  // sans rallonger le demarrage.
  lastFetchPWHL = millis() - FETCH_MS_SLOW + 25000;    // PWHL ~25 s apres le boot
  lastFetchNBA  = millis() - FETCH_MS_SLOW + 35000;    // NBA  ~35 s
  lastFetchNCAA = millis() - FETCH_MS_SLOW + 55000;    // NCAA ~55 s
  lastStandNBA  = millis() - STAND_MS + 45000;         // classement NBA ~45 s
  lastStandNCAA = millis() - STAND_MS + 65000;         // Top 6 NCAA ~65 s
  lastFetchCFL  = millis() - FETCH_MS_SLOW + 75000;    // CFL  ~75 s
  lastStandCFL  = millis() - STAND_MS + 85000;         // classement CFL ~85 s
  lastStandPWHL = millis() - STAND_MS + 95000;         // classement PWHL ~95 s
  lastFetchEPL  = millis() - FETCH_MS_SLOW + 95000;    // EPL  ~95 s
  lastStandEPL  = millis() - STAND_MS + 105000;        // classement EPL ~105 s
  lastFetchAHL  = millis() - FETCH_MS_SLOW + 115000;   // AHL  ~115 s
  lastStandAHL  = millis() - STAND_MS + 125000;        // classement AHL ~125 s
  lastFetchLHJMQ = millis() - FETCH_MS_SLOW + 135000;  // LHJMQ ~135 s
  lastStandLHJMQ = millis() - STAND_MS + 145000;       // classement LHJMQ ~145 s
  bootAnimStop();    // fin du defilement : le panneau est a nouveau libre
  render();          // affiche les matchs tout de suite
  logAdd("[t+" + String(millis() - tBoot) + "ms] boot termine, serveur actif");

  // Tache reseau separee : fait tourner fetchGames()/fetchWeather() sur son
  // propre coeur. En temps normal ca suffit a garder le serveur web reactif -
  // Watchdog SCOPE A netTask UNIQUEMENT (pas loopTask/serveur web/OTA, pour
  // eviter tout risque de redemarrage intempestif pendant une mise a jour
  // OTA qui prendrait du temps). 2 minutes = large marge au-dessus du pire
  // delai observe (35s) sur une connexion degradee, mais suffisamment court
  // pour ne plus jamais avoir a debrancher physiquement l'appareil.
  // IMPORTANT : ceci doit etre configure AVANT de creer netTask (voir plus
  // bas) - sinon netTask peut demarrer et appeler esp_task_wdt_add() avant
  // que le watchdog soit initialise, ce qui causait un boot-loop (bug reel,
  // trouve et corrige suite a un test sur le vrai panneau).
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_deinit();
  esp_task_wdt_config_t twdtConfig = {
    .timeout_ms = 120000,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  esp_task_wdt_init(&twdtConfig);
#else
  esp_task_wdt_init(120, true);
#endif

  // MAIS on a observe sur ce projet des connect() qui restent bloques bien
  // au-dela du timeout demande (ex. 35s alors que 5s etait demande, ou pire :
  // un blocage indefini qui exigeait de debrancher/rebrancher). C'est un bug
  // deja documente cote librairie ESP32 (le parametre de timeout n'est pas
  // toujours respecte), pas quelque chose qu'on peut garantir cote appli.
  // Le watchdog ci-dessus est le vrai filet de securite : si netTask reste
  // bloque plus de 2 minutes sans revenir (vraiment coince, pas juste lent),
  // l'appareil redemarre tout seul au lieu d'exiger une intervention manuelle.
  xTaskCreatePinnedToCore(netTask, "netTask", 12288, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(scrollTask, "scroll", 8192, NULL, 2, NULL, 1);   // 7.1.0 : defilement
}

// Vrai si au moins un match est actuellement en direct. Lu par netTask,
// qui est aussi l'unique ecrivain de games[]/gameCount -> pas de mutex
// necessaire ici (meme tache, acces sequentiel).
// Un match dont l'heure de debut est passee compte aussi (voir anyDue) :
// sinon le debut pouvait etre vu jusqu'a 15 min en retard.
static int localNowMin() {
  time_t t = time(nullptr);
  if (t < 1600000000) return -1;                 // heure pas encore synchronisee
  long s = ((long)(t % 86400) + tzOffsetSec + 86400L) % 86400L;
  return s / 60;
}
#define LIVE_OR_DUE(g, n) (anyLive(g, n) || anyDue(g, n, localNowMin()))
bool anyLiveGame()     { return LIVE_OR_DUE(games,     gameCount);     }
bool anyLiveGameNFL()  { return LIVE_OR_DUE(gamesNFL,  gameCountNFL);  }
bool anyLiveGameNHL()  { return LIVE_OR_DUE(gamesNHL,  gameCountNHL);  }
bool anyLiveGameNBA()  { return LIVE_OR_DUE(gamesNBA,  gameCountNBA);  }
bool anyLiveGameNCAA() { return LIVE_OR_DUE(gamesNCAA, gameCountNCAA); }
bool anyLiveGamePWHL() { return LIVE_OR_DUE(gamesPWHL, gameCountPWHL); }
bool anyLiveGameCFL()  { return LIVE_OR_DUE(gamesCFL,  gameCountCFL);  }
bool anyLiveGameEPL()  { return LIVE_OR_DUE(gamesEPL,  gameCountEPL);  }
bool anyLiveGameAHL()  { return LIVE_OR_DUE(gamesAHL,  gameCountAHL);  }
bool anyLiveGameLHJMQ() { return LIVE_OR_DUE(gamesLHJMQ, gameCountLHJMQ); }

// ====================== TACHE RESEAU (coeur separe) ======================
void netTask(void* pv) {
  esp_task_wdt_add(NULL);   // enregistre CETTE tache (netTask) aupres du watchdog configure dans setup()
  unsigned long lastHeapLog = 0;
  static bool wxLastOk = true;   // resultat de la DERNIERE tentative (pas wxValid, qui garde la derniere bonne donnee)
  for (;;) {
    unsigned long now = millis();
    unsigned long fetchInterval = anyLiveGame() ? FETCH_MS : FETCH_MS_SLOW;

    // Filet de securite en mode normal : si le WiFi est perdu plus de 60 s
    // (routeur redemarre alors que le tableau reste allume), on force une
    // reconnexion au reseau connu toutes les 60 s, en plus de l'auto-reconnect.
    static unsigned long wifiLostSince = 0, lastReconnect = 0;
    if (WiFi.status() == WL_CONNECTED) {
      if (wifiLostSince) logAdd("WiFi revenu apres " + String((now - wifiLostSince) / 1000) + " s");
      wifiLostSince = 0;
    } else {
      if (!wifiLostSince) { wifiLostSince = now; logAdd("WiFi perdu"); }
      if (now - wifiLostSince >= 60000 && now - lastReconnect >= 60000) {
        lastReconnect = now;
        logAdd("WiFi toujours perdu -> reconnexion forcee");
        WiFi.reconnect();
      }
    }

    if (WiFi.status() == WL_CONNECTED && !otaActive) {   // aucun fetch pendant une OTA
      ensurePublicDns();   // le DHCP remet son DNS a chaque bail : on reimpose 1.1.1.1 avant les fetchs (sans effet si deja en place)
      // Ligue a off : ses matchs sont lus quand meme, aux 15 min (nombre de matchs dans le menu de la page) ;
      // le tableau les ignore (sportOn).
      // Apres un echec (WiFi faible, serveur lent), nouvel essai dans FETCH_RETRY_MS au lieu de l'intervalle
      // complet : un echec au demarrage laissait le sport sans matchs pendant 15 min.
      if (now - lastFetch >= (cfgSportMLB ? fetchInterval : FETCH_MS_SLOW)) { lastFetch = now; if (!fetchGames()) lastFetch = millis() - fetchInterval + FETCH_RETRY_MS; else markDayRead(1); }

      unsigned long fetchIntervalNhl = nhlFavLive() ? FETCH_FAV_MS_NHL : (anyLiveGameNHL() ? FETCH_MS : FETCH_MS_SLOW);
      if (now - lastFetchNHL >= (cfgSportNHL ? fetchIntervalNhl : FETCH_MS_SLOW)) { lastFetchNHL = now; if (!fetchGamesNHL()) lastFetchNHL = millis() - fetchIntervalNhl + FETCH_RETRY_MS; else markDayRead(0); }
      if (cfgSportNHL) nhlSituationStep(now);   // avantage numerique (play-by-play), un match a la fois

      bool nflFavLive = cfgFavTeamNFL[0] && favIdxNFL >= 0 && favIdxNFL < gameCountNFL && gamesNFL[favIdxNFL].state == 1;
      unsigned long fetchIntervalNfl = nflFavLive ? FETCH_FAV_MS_NFL : (anyLiveGameNFL() ? FETCH_MS : FETCH_MS_SLOW);
      if (now - lastFetchNFL >= (cfgSportNFL ? fetchIntervalNfl : FETCH_MS_SLOW)) { lastFetchNFL = now; if (!fetchGamesNFL()) lastFetchNFL = millis() - fetchIntervalNfl + FETCH_RETRY_MS; else markDayRead(2); }

      unsigned long fetchIntervalNba = anyLiveGameNBA() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchNBA >= (cfgSportNBA ? fetchIntervalNba : FETCH_MS_SLOW)) { lastFetchNBA = now; if (!fetchGamesNBA()) lastFetchNBA = millis() - fetchIntervalNba + FETCH_RETRY_MS; else markDayRead(3); }

      unsigned long fetchIntervalNcaa = (cfgSportNCAA && anyLiveGameNCAA()) ? FETCH_MS : FETCH_MS_SLOW;   // off : cycle des conferences aux 15 min
      if (now - lastFetchNCAA >= (cfgSportNCAA ? fetchIntervalNcaa : FETCH_MS_SLOW)) {
        lastFetchNCAA = now;
        if (!fetchGamesNCAA() && ncaaCycleDone) lastFetchNCAA = millis() - fetchIntervalNcaa + FETCH_RETRY_MS;   // toutes les conferences en echec
        if (!ncaaCycleDone) lastFetchNCAA = millis() - fetchIntervalNcaa + 3000;
        else if (ncaaFetched) markDayRead(4);                     // cycle de toutes les conferences termine   // conference suivante dans ~3 s (les autres sports passent entre-temps)
      }

      unsigned long fetchIntervalPwhl = anyLiveGamePWHL() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchPWHL >= (cfgSportPWHL ? fetchIntervalPwhl : FETCH_MS_SLOW)) { lastFetchPWHL = now; if (!fetchGamesPWHL()) lastFetchPWHL = millis() - fetchIntervalPwhl + FETCH_RETRY_MS; else markDayRead(5); }

      unsigned long fetchIntervalCfl = anyLiveGameCFL() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchCFL >= (cfgSportCFL ? fetchIntervalCfl : FETCH_MS_SLOW)) { lastFetchCFL = now; if (!fetchGamesCFL()) lastFetchCFL = millis() - fetchIntervalCfl + FETCH_RETRY_MS; else markDayRead(6); }

      unsigned long fetchIntervalEpl = anyLiveGameEPL() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchEPL >= (cfgSportEPL ? fetchIntervalEpl : FETCH_MS_SLOW)) { lastFetchEPL = now; if (!fetchGamesEPL()) lastFetchEPL = millis() - fetchIntervalEpl + FETCH_RETRY_MS; else markDayRead(7); }

      unsigned long fetchIntervalAhl = anyLiveGameAHL() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchAHL >= (cfgSportAHL ? fetchIntervalAhl : FETCH_MS_SLOW)) { lastFetchAHL = now; if (!fetchGamesAHL()) lastFetchAHL = millis() - fetchIntervalAhl + FETCH_RETRY_MS; else markDayRead(8); }

      unsigned long fetchIntervalQm = anyLiveGameLHJMQ() ? FETCH_MS : FETCH_MS_SLOW;
      if (now - lastFetchLHJMQ >= (cfgSportLHJMQ ? fetchIntervalQm : FETCH_MS_SLOW)) { lastFetchLHJMQ = now; if (!fetchGamesLHJMQ()) lastFetchLHJMQ = millis() - fetchIntervalQm + FETCH_RETRY_MS; else markDayRead(9); }

      // Apres un ECHEC, on reessaie vite (2 min) au lieu d'attendre les 15 min
      // au complet -> evite qu'une icone perimee traine des heures si un
      // fetch rate au mauvais moment (ex: pile a la transition jour/nuit).
      unsigned long wxInterval = wxLastOk ? WX_MS : WX_RETRY_MS;
      if (now - lastWx >= wxInterval) { lastWx = now; wxLastOk = fetchWeather(); }

      // Classements : toutes les 30 min si succes, sinon reessai a 2 min.
      static bool standLastOk = false;
      unsigned long standInterval = standLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportMLB && now - lastStand >= standInterval) { lastStand = now; standLastOk = fetchStandings(); }

      static bool standNhlLastOk = false;
      unsigned long standIntervalNhl = standNhlLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportNHL && now - lastStandNHL >= standIntervalNhl) { lastStandNHL = now; standNhlLastOk = fetchStandingsNHL(); }

      static bool standNflLastOk = false;
      unsigned long standIntervalNfl = standNflLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportNFL && now - lastStandNFL >= standIntervalNfl) { lastStandNFL = now; standNflLastOk = fetchStandingsNFL(); }

      static bool standNbaLastOk = false;
      unsigned long standIntervalNba = standNbaLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportNBA && now - lastStandNBA >= standIntervalNba) { lastStandNBA = now; standNbaLastOk = fetchStandingsNBA(); }

      static bool standCflLastOk = false;
      unsigned long standIntervalCfl = standCflLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportCFL && now - lastStandCFL >= standIntervalCfl) { lastStandCFL = now; standCflLastOk = fetchStandingsCFL(); }
      static bool standPwhlLastOk = false;
      unsigned long standIntervalPwhl = standPwhlLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportPWHL && now - lastStandPWHL >= standIntervalPwhl) { lastStandPWHL = now; standPwhlLastOk = fetchStandingsPWHL(); }

      static bool standEplLastOk = false;
      unsigned long standIntervalEpl = standEplLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportEPL && now - lastStandEPL >= standIntervalEpl) { lastStandEPL = now; standEplLastOk = fetchStandingsEPL(); }

      static bool standAhlLastOk = false;
      unsigned long standIntervalAhl = standAhlLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportAHL && now - lastStandAHL >= standIntervalAhl) { lastStandAHL = now; standAhlLastOk = fetchStandingsAHL(); }

      static bool standQmLastOk = false;
      unsigned long standIntervalQm = standQmLastOk ? STAND_MS : WX_RETRY_MS;
      if (cfgSportLHJMQ && now - lastStandLHJMQ >= standIntervalQm) { lastStandLHJMQ = now; standQmLastOk = fetchStandingsLHJMQ(); }

      static bool rankNcaaLastOk = false;
      unsigned long rankIntervalNcaa = rankNcaaLastOk ? STAND_MS : 10UL * 60UL * 1000UL;   // fichier lourd : 30 min si ok, 10 min si echec
      if (cfgSportNCAA && (rankForceNCAA || now - lastStandNCAA >= rankIntervalNcaa)) { rankForceNCAA = false; lastStandNCAA = now; rankNcaaLastOk = fetchRankingsNCAA(); }

      upcomingStep(millis());   // matchs a venir : une lecture au plus, apres celles des matchs du jour
      fwStep(now);   // mise a jour du firmware : verification periodique, installation sur demande de la web UI
    }
    // RAM libre + plus gros bloc contigu + RSSI WiFi, toutes les 60s : permet
    // de VOIR objectivement si la RAM se fragmente ou si le signal WiFi
    // decroche, plutot que de le supposer.
    if (now - lastHeapLog >= 60000) {
      lastHeapLog = now;
      logAdd("RAM libre: " + String(ESP.getFreeHeap()) + " octets, plus gros bloc: " +
             String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)) + " octets, RSSI: " +
             String(WiFi.RSSI()) + " dBm");
    }
    esp_task_wdt_reset();   // "nourrit" le watchdog - une iteration complete vient de se terminer
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// ====================== LOOP ======================
// ====================== CEDULE (ecran eteint / allume) ======================
// Vrai si l'heure locale t tombe dans une plage d'extinction (de cfgSchedOff a cfgSchedOnT,
// commencant un jour coche). Calcul en minutes de la semaine : gere la nuit et samedi -> dimanche.
static bool schedInWindow(const struct tm& t) {
  if (!cfgSchedOn || !cfgSchedDays) return false;
  int dur = ((int)cfgSchedOnT - (int)cfgSchedOff + 1440) % 1440;
  if (dur == 0) return false;                      // meme heure pour eteindre et allumer : rien a faire
  int w = t.tm_wday * 1440 + t.tm_hour * 60 + t.tm_min;
  for (int d = 0; d < 7; d++) {
    if (!(cfgSchedDays & (1 << d))) continue;
    int start = d * 1440 + cfgSchedOff;
    if ((w - start + 10080) % 10080 < dur) return true;
  }
  return false;
}

// On agit seulement au debut et a la fin d'une plage : l'ecran rallume a la main pendant
// la plage reste allume jusqu'a la prochaine extinction prevue.
static void scheduleTick(unsigned long now) {
  static unsigned long last = 0;
  static bool prevIn = false;
  if (!schedReset && now - last < 5000) return;
  last = now;
  time_t tt = time(nullptr);
  struct tm t; localtime_r(&tt, &t);
  if (t.tm_year < 124) return;                     // heure pas encore recue (NTP)
  bool in = schedInWindow(t);
  if (schedReset) {                                // demarrage ou cedule modifiee : on applique l'etat actuel
    schedReset = false;
    if (in != schedBlank) {
      schedBlank = in; dirty = true;
      logAdd(in ? "Cedule : ecran eteint (plage en cours)" : "Cedule : ecran allume (hors plage)");
    }
  } else if (in != prevIn) {
    schedBlank = in; dirty = true;
    if (!in && !cfgScreenOn) { cfgScreenOn = true; cfgSaveAt = millis(); cfgSavePending = true; }   // "allumer" = allumer, meme si eteint a la main
    logAdd(in ? "Cedule : ecran eteint" : "Cedule : ecran allume");
  }
  prevIn = in;
}

// 7.1.0 : tache de defilement (coeur 1, priorite au-dessus de loop) : une image a intervalle fixe,
// la bande avance d'un pas exact par image. Rend l'ecran a loop() pour les animations, l'adresse,
// la meteo plein ecran, l'ecran eteint et le mode rotation. Laisse toujours un peu de temps a loop().
static bool scrollWanted() {
  return cfgScroll && screenOn() && anySportOn() && !wxOvrOn && !anim.active && !goalReq.pending && !identUntil && !otaActive;
}
void scrollTask(void*) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    if (!scrollWanted()) {
      if (scrollOwns) { scrollOwns = false; dirty = true; }
      vTaskDelay(pdMS_TO_TICKS(40)); last = xTaskGetTickCount(); continue;
    }
    if (!scrollOwns) { scrollOwns = true; vTaskDelay(pdMS_TO_TICKS(60)); last = xTaskGetTickCount(); }   // loop() finit son image
    int step = cfgScrollSpd > 30 ? 2 : 1;
    TickType_t per = pdMS_TO_TICKS(max(1, 1000 * step / (int)cfgScrollSpd));
    if (render()) { dma->show(); scrollPos += step; }
    TickType_t nowT = xTaskGetTickCount();
    if (nowT - last >= per) { last = nowT; vTaskDelay(1); }          // image trop lente : on cede quand meme le processeur
    else vTaskDelayUntil(&last, per);
  }
}

void loop() {
  // ----- Mode portail de configuration -----
  if (apMode) {
    dnsServer.processNextRequest();
    server.handleClient();
    portalRetrySaved();   // apres une panne : retente le reseau connu, redemarre des qu'il revient
    return;
  }

  // ----- Mode normal -----
  server.handleClient();
  ElegantOTA.loop();
  if (otaRebootAt && (long)(millis() - otaRebootAt) >= 0) {
    logAdd("OTA: redemarrage");
    flushCfg();
    cleanRestart();
  }
  if (otaActive) return;   // OTA en cours : tout le temps CPU va au serveur web (pas de rendu/animation)

  // Reset WiFi differe (demande depuis la web UI) : execute ici, hors
  // contexte HTTP. On efface nos identifiants NVS et on redemarre ;
  // au reboot, connectSTA() trouve un SSID vide et lance le portail.
  if (wifiResetPending && millis() >= wifiResetAt) {
    wifiResetPending = false;
    logAdd("Effacement WiFi (NVS) et redemarrage en mode config...");
    flushCfg();
    clearWifi();
    delay(300);
    cleanRestart();
  }

  if (wxSavePending) { wxSavePending = false; saveCfg(); }   // ville resolue par netTask -> NVS (un seul ecrivain : loop)
  if (cfgSavePending && millis() - cfgSaveAt >= CFG_SAVE_DELAY_MS) flushCfg();   // reglages de la web UI : 2,5 s apres le dernier changement

  unsigned long now = millis();
  scheduleTick(now);
  boardScanStep();             // reponses de la recherche des autres tableaux (non bloquant)
  nhlDelayPublish();           // delai tele LNH : affiche les fetchs dont le retard est passe
  { static unsigned long lastWin = 0; if (now - lastWin >= 1000) { lastWin = now; winScan(); } }   // victoire du favori
  if (animTick(now)) return;   // animation de but/touche en cours : elle a l'ecran pour elle seule (serveur web deja servi plus haut)
  if (identTick(now)) return;  // "Afficher l'adresse" : nom et IP plein ecran quelques secondes
  if (now - lastRotate >= (unsigned long)cfgRotationSec * 1000) {
    lastRotate = now;
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    if (rotCount > 0) {
      // Avance de 1 (comme NHL/NFL) : renderUnified() n'affiche qu'UN SEUL
      // panneau MLB principal par tick desormais (le "extra" du panneau libre
      // utilise son propre compteur separe), plus 3 comme avant l'ajout de
      // la NHL/NFL. Avec l'ancien pas de 3, (rotBase+3)%rotCount ne bougeait
      // JAMAIS quand rotCount valait 1, 2, 3 ou 6 - rotation completement
      // figee (bug reel, confirme par calcul et vu sur le vrai panneau avec
      // exactement 3 matchs).
      rotBase = (rotBase + 1) % rotCount;
    }
    if (rotCountNHL > 0) rotBaseNHL = (rotBaseNHL + 1) % rotCountNHL;
    if (rotCountNFL > 0) rotBaseNFL = (rotBaseNFL + 1) % rotCountNFL;
    if (rotCountNBA > 0) rotBaseNBA = (rotBaseNBA + 1) % rotCountNBA;
    if (rotCountNCAA > 0) rotBaseNCAA = (rotBaseNCAA + 1) % rotCountNCAA;
    if (rotCountPWHL > 0) rotBasePWHL = (rotBasePWHL + 1) % rotCountPWHL;
    if (rotCountCFL > 0) rotBaseCFL = (rotBaseCFL + 1) % rotCountCFL;
    if (rotCountEPL > 0) rotBaseEPL = (rotBaseEPL + 1) % rotCountEPL;
    if (rotCountAHL > 0) rotBaseAHL = (rotBaseAHL + 1) % rotCountAHL;
    if (rotCountLHJMQ > 0) rotBaseLHJMQ = (rotBaseLHJMQ + 1) % rotCountLHJMQ;
    sportWinRot = (sportWinRot + 1) % 2520;  // fenetre de sports (2520 = multiple de 1..9 : pas de saut quand le nombre de sports change)
    combinedStandRot++;   // classement combine MLB+NHL (drawStandingsCombined fait le modulo)
    freeSportRot = (freeSportRot + 1) % NSPORT;
    forceOn = false;   // match choisi dans la page web : une seule etape, puis la rotation reprend
    dirty = true;
    xSemaphoreGive(dataMutex);
  }

  wxOverride();                 // meteo plein ecran : s'eteint seule a l'echeance
  if (scrollOwns) {             // chrono LNH : le texte descend chaque seconde, la bande le redessine
    if (now - lastClockTick >= 250) { lastClockTick = now; tickNhlClock(false); }
    return;
  }
  // 7.1.0 : defilement : scrollTask a l'ecran pour elle seule (meteo, chrono, rendu)

  // Animation limitee a PLUIE/BRUINE, NEIGE et SOLEIL (mouvement utile :
  // gouttes qui tombent, flocons qui volent, rayons qui pulsent). Lune/nuage/orage restent
  // statiques pour eviter le scintillement (pas de double buffering avec 4
  // panneaux). weatherVisible approxime les cas ou la meteo apparait a l'ecran.
  {
    bool weatherVisible = cfgForceWeather || (rotCount < 3) || wxOvrOn;
    int cat = wxValid ? wxCategory(wxCode, wxIsDay) : WX_CLOUD;
    if (screenOn() && weatherVisible && (cat == WX_RAIN || cat == WX_SNOW || cat == WX_SUN) &&
        now - lastAnim >= 180) {
      lastAnim = now;
      animFrame++;
      renderWeatherOnly();   // redessine SEULEMENT le(s) panneau(x) meteo, pas tout l'ecran
    }
  }


  // Chrono NHL live : verifie 4x/s, ne redessine que quand la seconde change.
  if (now - lastClockTick >= 250) {
    lastClockTick = now;
    tickNhlClock(true);
  }

  if (dirty) {
    unsigned long tR = millis();
    bool drew = render();
    unsigned long dR = millis() - tR;
    if (drew) dirty = false;   // sinon on reessaie au prochain tour de loop() plutot que de perdre la mise a jour
    static unsigned long lastSlowLog = 0;
    if (dR > 50 && millis() - lastSlowLog > 5000) {   // render lent = etouffe le serveur web
      lastSlowLog = millis();
      logAdd("render() lent: " + String(dR) + "ms");
    }
  }
  dma->show();   // copie vers les panneaux les pixels changes (render, meteo animee, chrono LNH)
}
