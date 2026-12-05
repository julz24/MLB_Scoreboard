// ============================================================
//  t8_mise_a_jour.ino - Mise a jour du firmware depuis les releases GitHub.
//  Onglet du croquis MLB_Scoreboard : l'IDE Arduino colle les onglets .ino a la
//  suite de MLB_Scoreboard.ino, par ordre alphabetique (t1, t2, ... t8).
// ============================================================
// Fonctionnement :
//  - netTask verifie la derniere release de FW_REPO ~2 min apres le demarrage puis
//    toutes les 6 h (et sur le bouton "Verifier" de la web UI). Il ne fait que
//    SIGNALER une nouvelle version : l'installation se fait seulement sur le bouton
//    "Installer" de la web UI.
//  - Toutes les connexions de mise a jour VERIFIENT le certificat TLS (paquet de
//    certificats racine integre au core ESP32) : pas de setInsecure() ici, un faux
//    serveur ne peut pas faire installer un autre firmware.
//  - Le .bin est controle par sa somme SHA-256 (champ "digest" de l'API GitHub)
//    AVANT d'etre marque comme partition de demarrage ; en cas d'ecart, rien n'est
//    installe et l'ancien firmware reste en place.

#define FW_CHECK_EVERY_MS (6UL * 3600UL * 1000UL)
#define FW_FIRST_CHECK_MS (2UL * 60UL * 1000UL)

// "v1.10.2" / "1.10.2" -> 1010002 (comparaison numerique, pas alphabetique). -1 = illisible.
static long fwVersionNum(const char* v) {
  if (!v) return -1;
  if (*v == 'v' || *v == 'V') v++;
  int a = 0, b = 0, c = 0;
  if (sscanf(v, "%d.%d.%d", &a, &b, &c) < 2) return -1;
  return (long)a * 1000000L + (long)b * 1000L + c;
}

// code = FW_E_* (traduit par la web UI) ; msg = texte des logs.
static void fwSetError(uint8_t code, const char* msg) {
  fwErrCode = code;
  fwStat = FW_ERROR;
  logAdd(String("MAJ: ") + msg);
}

// Lit la derniere release publiee. Renvoie true si la reponse a ete comprise.
bool fwCheck() {
  if (!FW_REPO[0]) { fwSetError(FW_E_CONFIG, "depot non configure (FW_REPO dans version.h)"); return false; }
  fwStat = FW_CHECKING;
  int len = 0;
  uint8_t* buf = httpsDownload("MAJ", "api.github.com",
                               String("https://api.github.com/repos/") + FW_REPO + "/releases/latest",
                               200000, len, 30000, true);
  if (!buf) { fwSetError(FW_E_UNREACHABLE, "serveur de mises a jour injoignable"); return false; }

  JsonDocument filter;
  filter["tag_name"] = true;
  filter["body"] = true;                             // nouveautes (message de l'etiquette, voir le workflow)
  JsonObject af = filter["assets"][0].to<JsonObject>();
  af["name"] = true;
  af["size"] = true;
  af["digest"] = true;
  af["browser_download_url"] = true;
  JsonDocument doc(&psramAllocator);
  DeserializationError err = deserializeJson(doc, (char*)buf, len, DeserializationOption::Filter(filter));
  free(buf);
  if (err) { fwSetError(FW_E_BAD_REPLY, "reponse illisible"); return false; }

  const char* tag = doc["tag_name"] | "";
  if (!tag[0]) { fwSetError(FW_E_NO_RELEASE, "aucune version publiee"); return false; }
  JsonObject asset;
  for (JsonObject a : doc["assets"].as<JsonArray>())
    if (strcmp(a["name"] | "", FW_ASSET) == 0) { asset = a; break; }
  if (asset.isNull()) { fwSetError(FW_E_NO_FILE, "version publiee sans " FW_ASSET); return false; }

  strncpy(fwLatest, tag[0] == 'v' || tag[0] == 'V' ? tag + 1 : tag, sizeof(fwLatest) - 1);
  fwLatest[sizeof(fwLatest) - 1] = 0;
  strncpy(fwUrl, asset["browser_download_url"] | "", sizeof(fwUrl) - 1); fwUrl[sizeof(fwUrl) - 1] = 0;
  fwSize = asset["size"] | 0;
  const char* dg = asset["digest"] | "";          // "sha256:<64 hex>" (absent sur les tres vieilles releases)
  fwSha[0] = 0;
  if (strncmp(dg, "sha256:", 7) == 0 && strlen(dg) == 71) { strncpy(fwSha, dg + 7, 64); fwSha[64] = 0; }

  long have = fwVersionNum(FW_VERSION), latest = fwVersionNum(fwLatest);
  const char* body = doc["body"] | "";
  strncpy(fwNotes, body, sizeof(fwNotes) - 1); fwNotes[sizeof(fwNotes) - 1] = 0;
  fwErrCode = FW_E_NONE;
  fwStat = (latest > have) ? FW_AVAILABLE : FW_UP_TO_DATE;
  // Nouveau firmware plus gros que la partition de ce tableau (ancienne disposition "Minimal
  // SPIFFS", 1,9 Mo) : impossible par le WiFi, la web UI demande une installation par USB.
  const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);
  if (fwStat == FW_AVAILABLE && slot && fwSize > slot->size) {
    fwSetError(FW_E_USB, ("version " + String(fwLatest) + " trop grosse pour la partition (" + String(fwSize) + " > " + String(slot->size) + " octets) : installation par USB").c_str());
    return true;
  }
  logAdd("MAJ: version installee " FW_VERSION ", derniere release " + String(fwLatest) +
         (fwStat == FW_AVAILABLE ? " -> mise a jour disponible" : " -> a jour"));
  return true;
}

// Ecran pendant l'installation (le rendu normal est suspendu par otaActive).
static void fwPanel(int pct) {
  dma->fillScreen(0);
  dma->setTextSize(1);
  dma->setTextColor(C(239, 159, 39));
  dma->setCursor(2, 1);
  dma->print(T("Mise a jour ", "Updating to "));
  dma->print(fwLatest);
  dma->drawRect(2, 14, W - 4, 8, C(90, 90, 90));
  if (pct > 0) dma->fillRect(4, 16, (W - 8) * pct / 100, 4, C(0, 200, 70));
  dma->setTextColor(C(150, 150, 150));
  dma->setCursor(2, 24);
  dma->print(T("Ne pas debrancher", "Do not unplug"));
  dma->show();
}

// Detail d'un echec de la bibliotheque Update, pour le journal : code et texte de l'erreur
// (ex. 9 = activation de la partition refusee, 4 = relecture), partition visee et partition en
// marche (avec son etat de validation), temps depuis le demarrage et memoire libre.
// "firmware refuse" disparaissait apres un simple redemarrage : ces valeurs doivent dire pourquoi.
void fwLogUpdateErr() {
  const esp_partition_t* run = esp_ota_get_running_partition();
  const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
  esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
  if (run) esp_ota_get_state_partition(run, &st);
  logAdd("MAJ: erreur Update " + String(Update.getError()) + " (" + String(Update.errorString()) + ")" +
         ", vers " + String(nxt ? nxt->label : "?") + ", en marche " + String(run ? run->label : "?") +
         " etat " + String((int)st) + ", depuis " + String(millis() / 60000UL) + " min" +
         ", memoire " + String(ESP.getFreeHeap()) + " / bloc " + String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
}

// 5.0.5 : diagnostic de "firmware refuse" (Update 9 = esp_ota_set_boot_partition refuse) GARDE en memoire
// permanente : le refus disparait au redemarrage et le journal en RAM avec lui. On refait nous-memes la
// verification de l'image (esp_image_verify) et l'activation, codes ESP-IDF au journal ; si l'activation
// passe au 2e essai, la mise a jour est bonne (ESP-IDF a lui-meme valide l'image).
static bool fwRetryActivate() {
  const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
  if (!nxt) return false;
  esp_partition_pos_t pos = {nxt->address, nxt->size};
  esp_image_metadata_t md;
  esp_err_t ev = esp_image_verify(ESP_IMAGE_VERIFY, &pos, &md);
  esp_err_t eb = esp_ota_set_boot_partition(nxt);
  String d = "MAJ diag " + String(fwLatest) + " : verif image " + esp_err_to_name(ev) + ", activation " + esp_err_to_name(eb) +
             ", RAM interne " + String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)) + " / bloc " +
             String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)) + ", PSRAM bloc " +
             String(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)) + ", depuis " + String(millis() / 60000UL) + " min";
  logAdd(d);
  Preferences p;
  if (p.begin("diag", false)) { p.putString("maj", d); p.end(); }
  return eb == ESP_OK;
}
// Tout debut du demarrage : active la mise a jour refusee avant le redemarrage (5.5.2), puis redemarre dessus.
// En cas d'echec, demarrage normal sur la version actuelle ; fwDiagBoot le note au journal.
void fwActivateAtBoot() {
  Preferences p;
  if (!p.begin("diag", false)) return;
  if (p.getBool("act", false)) {
    p.remove("act");
    const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
    esp_err_t e = nxt ? esp_ota_set_boot_partition(nxt) : ESP_ERR_NOT_FOUND;
    p.putString("act2", e == ESP_OK ? "activation reussie au demarrage" : String("activation au demarrage : ") + esp_err_to_name(e));
    p.end();
    if (e == ESP_OK) { delay(100); ESP.restart(); }
    return;
  }
  p.end();
}
// Au demarrage : diagnostic d'un refus d'avant le redemarrage (une seule fois).
void fwDiagBoot() {
  Preferences p;
  if (!p.begin("diag", false)) return;
  String d = p.getString("maj", "");
  if (d.length()) { logAdd("Avant redemarrage : " + d); p.remove("maj"); }
  d = p.getString("act2", "");
  if (d.length()) { logAdd("MAJ: " + d); p.remove("act2"); }
  p.end();
}

// Telecharge et installe fwUrl. Ne revient pas en cas de succes (redemarrage).
void fwInstall() {
  if (fwStat != FW_AVAILABLE || !fwUrl[0]) return;
  if (!fwSha[0]) { fwSetError(FW_E_NO_CHECKSUM, "version publiee sans somme SHA-256"); return; }
  logAdd("MAJ: installation de " + String(fwLatest) + " (" + String(fwSize) + " octets)");
  otaActive = true;                                  // suspend fetchs et rendu (comme ElegantOTA)
  fwStat = FW_INSTALLING; fwProgress = 0;
  flushCfg();                                        // reglages en attente : ecrits avant le redemarrage
  fwPanel(0);

  WiFiClientSecure client;
  client.setTimeout(20000);
  client.setHandshakeTimeout(15);
  HTTPClient https;
  bool ok = false, readyToEnd = false;   // readyToEnd : telechargement complet et SHA bonne, reste a valider (Update.end)
  const char* why = "echec inconnu";
  uint8_t whyCode = FW_E_INVALID;
  // GitHub redirige le telechargement vers son stockage (autre serveur). Les redirections sont
  // suivies ici plutot que par HTTPClient : chaque nouvelle connexion doit rattacher le paquet
  // de certificats (voir tlsVerified), ce que HTTPClient ne fait pas.
  String url = fwUrl;
  bool begun = false;
  int code = -1;
  for (int hop = 0; hop < 5; hop++) {
    tlsVerified(client);
    if (!https.begin(client, url)) break;
    begun = true;
    https.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    https.setTimeout(20000);
    https.useHTTP10(true);
    const char* hdrs[] = {"Location"};
    https.collectHeaders(hdrs, 1);
    netStep("MAJ");
    code = https.GET();
    if (code < 0) logAdd("MAJ: telechargement HTTP " + String(code) + " (" + HTTPClient::errorToString(code) + ")" + tlsError(client));
    if (code != 301 && code != 302 && code != 303 && code != 307 && code != 308) break;
    String loc = https.header("Location");
    https.end();
    client.stop();
    begun = false;
    if (!loc.startsWith("https://")) { code = -1; break; }
    url = loc;
  }
  if (begun) {
    int len = https.getSize();
    if (code != 200) { why = "telechargement refuse"; whyCode = FW_E_REFUSED; }
    else if (len <= 0 || (fwSize > 0 && (uint32_t)len != fwSize)) { why = "taille inattendue"; whyCode = FW_E_SIZE; }
    else if (!Update.begin(len, U_FLASH)) { why = "pas de place pour le firmware"; whyCode = FW_E_NO_ROOM; fwLogUpdateErr(); }
    else {
      mbedtls_sha256_context sha;
      mbedtls_sha256_init(&sha);
      mbedtls_sha256_starts(&sha, 0);
      static uint8_t chunk[4096];
      WiFiClient* stream = https.getStreamPtr();
      int got = 0, lastPct = -1;
      unsigned long tIdle = millis(), tFeed = millis();
      bool writeErr = false;
      while (got < len && millis() - tIdle < 20000) {
        if (millis() - tFeed > 2000) { tFeed = millis(); netStep("MAJ"); }
        int avail = stream->available();
        if (avail <= 0) { if (!stream->connected()) break; delay(2); continue; }
        int r = stream->read(chunk, min(avail, (int)sizeof(chunk)));
        if (r <= 0) continue;
        if (Update.write(chunk, r) != (size_t)r) { writeErr = true; break; }
        mbedtls_sha256_update(&sha, chunk, r);
        got += r; tIdle = millis();
        int pct = (int)((int64_t)got * 100 / len);
        if (pct / 5 != lastPct / 5) { lastPct = pct; fwProgress = pct; fwPanel(pct); }
      }
      uint8_t dig[32];
      mbedtls_sha256_finish(&sha, dig);
      mbedtls_sha256_free(&sha);
      char hex[65];
      for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", dig[i]);
      if (writeErr) { why = "erreur d'ecriture en flash"; whyCode = FW_E_WRITE; fwLogUpdateErr(); }
      else if (got != len) { why = "telechargement interrompu"; whyCode = FW_E_INTERRUPTED; }
      else if (strcasecmp(hex, fwSha) != 0) { why = "somme SHA-256 differente"; whyCode = FW_E_CHECKSUM; }
      else readyToEnd = true;
      if (!readyToEnd) Update.abort();
    }
    https.end();
  } else {
    why = "adresse de telechargement invalide"; whyCode = FW_E_BAD_URL;
  }
  client.stop();
  // 5.0.3 : validation APRES la fermeture de la connexion TLS. Faite pendant le TLS (~40 Ko de RAM interne
  // occupes, plus gros bloc ~34 Ko), l'activation echouait (Update 9) alors que le meme fichier passait par
  // la page OTA (sans TLS).
  if (readyToEnd) {
    if (Update.end(false)) ok = true;
    else {
      fwLogUpdateErr();
      if (fwRetryActivate()) { ok = true; logAdd("MAJ: activation reussie au 2e essai"); }
      else {
        // 5.5.2 : image bien ecrite (SHA bonne) mais validation en echec apres un long temps de marche
        // (diag : verif image ESP_FAIL). Elle passe au demarrage : on redemarre et fwActivateAtBoot l'active.
        Update.abort();
        Preferences p;
        if (p.begin("diag", false)) { p.putBool("act", true); p.end(); }
        logAdd("MAJ: activation reportee au redemarrage");
        delay(500);
        cleanRestart();
      }
    }
  }

  if (ok) {
    logAdd("MAJ: " + String(fwLatest) + " installee, redemarrage");
    delay(500);
    cleanRestart();
  }
  fwSetError(whyCode, why);
  fwStat = FW_AVAILABLE;                             // on peut reessayer depuis la web UI
  otaActive = false;
  dirty = true;                                      // reaffiche les matchs
}

// Appele a chaque tour de netTask (WiFi connecte, pas d'OTA ElegantOTA en cours).
void fwStep(unsigned long now) {
  static unsigned long lastCheck = 0;
  static bool first = true;
  if (fwInstallReq) { fwInstallReq = false; fwInstall(); return; }
  bool due = first ? (now >= FW_FIRST_CHECK_MS) : (now - lastCheck >= FW_CHECK_EVERY_MS);
  if (fwCheckReq || due) {
    fwCheckReq = false; first = false; lastCheck = now;
    // Echec (serveur injoignable au demarrage, WiFi faible) : nouvel essai dans 10 min au lieu de 6 h.
    if (!fwCheck() && fwStat == FW_ERROR) lastCheck = millis() - FW_CHECK_EVERY_MS + 600000UL;
  }
}

// /api/fw?do=check | install : la web UI demande, netTask execute (jamais dans le contexte HTTP).
// /api/fw?do=notes : nouveautes de la derniere version, en texte brut (fenetre de la web UI).
void handleFw() {
  String d = server.arg("do");
  if (d == "notes") { server.send(200, "text/plain; charset=utf-8", fwNotes); return; }
  if (d == "check") { fwCheckReq = true; fwStat = FW_CHECKING; }
  else if (d == "install" && fwStat == FW_AVAILABLE) fwInstallReq = true;
  else { server.send(400, "text/plain", "?"); return; }
  server.send(200, "text/plain", "ok");
}
