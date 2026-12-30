// ============================================================
//  t1_dessin.ino - Dessin : couleurs d'equipes, logos, panneaux de match, classements, meteo, animation de but.
//  Onglet du croquis MLB_Scoreboard : l'IDE Arduino colle les onglets .ino a la
//  suite de MLB_Scoreboard.ino, par ordre alphabetique (t1, t2, ... t7).
// ============================================================

// ====================== COULEUR ======================
uint16_t C(uint8_t r, uint8_t g, uint8_t b) { return dma->color565(r, g, b); }

// Abreviation d'une equipe par son id (reutilise la table de logos_mlb.h)
const char* mlbAbbrById(int id) {
  for (int i = 0; i < MLB_LOGO_COUNT; i++)
    if (MLB_LOGOS[i].id == id) return MLB_LOGOS[i].abbr;
  return "???";
}

// Couleur officielle (primaire) d'une equipe par son id, pour le classement.
// Valeurs RGB24 ; converties en 565 a l'affichage via C().
uint32_t mlbTeamRGB(int id) {
  switch (id) {
    case 108: return 0xBA0021;  // LAA  rouge
    case 109: return 0xA71930;  // ARI  rouge sedona
    case 110: return 0xDF4601;  // BAL  orange
    case 111: return 0xBD3039;  // BOS  rouge
    case 112: return 0x0E3386;  // CHC  bleu
    case 113: return 0xC6011F;  // CIN  rouge
    case 114: return 0x00385D;  // CLE  bleu marine
    case 115: return 0x333366;  // COL  violet
    case 116: return 0x0C2340;  // DET  marine
    case 117: return 0xEB6E1F;  // HOU  orange
    case 118: return 0x004687;  // KC   bleu
    case 119: return 0x005A9C;  // LAD  bleu
    case 120: return 0xAB0003;  // WSH  rouge
    case 121: return 0xFF5910;  // NYM  orange
    case 133: return 0x23FFDB;  // ATH  vert (officiel, eclairci pour visibilite sur fond noir)
    case 134: return 0xFDB827;  // PIT  jaune
    case 135: return 0xFFC425;  // SD   or
    case 136: return 0x005C5C;  // SEA  Northwest Green
    case 137: return 0xFD5A1E;  // SF   orange
    case 138: return 0xC41E3A;  // STL  rouge
    case 139: return 0x8FBCE6;  // TB   columbia blue
    case 140: return 0x003278;  // TEX  bleu
    case 141: return 0x134A8E;  // TOR  bleu
    case 142: return 0x002B5C;  // MIN  marine
    case 143: return 0xE81828;  // PHI  rouge
    case 144: return 0xCE1141;  // ATL  rouge
    case 145: return 0xC4CED4;  // CWS  argent
    case 146: return 0x00A3E0;  // MIA  bleu clair
    case 147: return 0xC4CED3;  // NYY  grey
    case 158: return 0xFFC52F;  // MIL  jaune
    default:  return 0xEBEBEB;  // inconnu : blanc casse
  }
}

// Couleur d'accent (visible sur fond noir) par equipe NHL, pour le classement.
// APPROXIMATIF : couleurs choisies pour lisibilite sur LED (evite les tons
// trop pres du noir comme certains "primary" officiels) - a ajuster une
// fois vues sur le vrai panneau, comme les logos.
uint32_t nhlTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"ANA",0xF47A38},{"BOS",0xFFB81C},{"BUF",0x003087},{"CGY",0xD2001C},
    {"CAR",0xCE1126},{"CHI",0xCF0A2C},{"COL",0x6F263D},{"CBJ",0x002654},
    {"DAL",0x006847},{"DET",0xCE1126},{"EDM",0xFF4C00},{"FLA",0xC8102E},
    {"LAK",0xA2AAAD},{"MIN",0x154734},{"MTL",0xAF1E2D},{"NSH",0xFFB81C},
    {"NJD",0xCE1126},{"NYI",0xF47D30},{"NYR",0x0038A8},{"OTT",0xDA1A32},
    {"PHI",0xF74902},{"PIT",0xFCB514},{"SJS",0x006D75},{"STL",0x002F87},
    {"TBL",0x002868},{"TOR",0x00205B},{"UTA",0x6CACE4},{"VGK",0xB4975A},
    {"WSH",0xC8102E},{"WPG",0x004C97},{"SEA",0x639FB6},{"VAN",0x00205B},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return 0xEBEBEB;
}

// Couleur d'accent NFL par equipe, meme principe que mlbTeamRGB/nhlTeamRGB.
uint32_t nflTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"ARI",0x97233F},{"ATL",0xA71930},{"BAL",0x241773},{"BUF",0x00338D},
    {"CAR",0x0085CA},{"CHI",0xC83803},{"CIN",0xFB4F14},{"CLE",0xFF3C00},
    {"DAL",0x869397},{"DEN",0xFB4F14},{"DET",0x0076B6},{"GB", 0x203731},
    {"HOU",0x03202F},{"IND",0x002C5F},{"JAX",0xD7A22A},{"KC", 0xE31837},
    {"LV", 0xA5ACAF},{"LAC",0x0080C6},{"LAR",0x003594},{"MIA",0x008E97},
    {"MIN",0x4F2683},{"NE", 0xC60C30},{"NO", 0xD3BC8D},{"NYG",0x0B2265},
    {"NYJ",0x125740},{"PHI",0x004C54},{"PIT",0xFFB612},{"SF", 0xAA0000},
    {"SEA",0x69BE28},{"TB", 0xD50A0A},{"TEN",0x4B92DB},{"WSH",0x5A1414},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return 0xEBEBEB;
}

// Couleur d'accent par equipe NBA pour le classement (eclaircie quand la
// couleur officielle est trop sombre sur LED) - a ajuster apres un test visuel.
uint32_t nbaTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"ATL",0xE03A3E},{"BOS",0x2FB36A},{"BKN",0xCCCCCC},{"CHA",0x00A3AD},
    {"CHI",0xCE1141},{"CLE",0xC8305A},{"DAL",0x00A0E0},{"DEN",0xFEC524},
    {"DET",0xC8102E},{"GS", 0xFFC72C},{"HOU",0xCE1141},{"IND",0xFDBB30},
    {"LAC",0xC8102E},{"LAL",0xFDB927},{"MEM",0x7B9AD6},{"MIA",0xF9423A},
    {"MIL",0x3DAA5C},{"MIN",0x78BE20},{"NO", 0xC8102E},{"NY", 0xF58426},
    {"OKC",0x007AC1},{"ORL",0x0077C0},{"PHI",0xED174C},{"PHX",0xE56020},
    {"POR",0xE03A3E},{"SAC",0x9A6BD0},{"SA", 0xC4CED4},{"TOR",0xCE1141},
    {"UTAH",0xF9A01B},{"WSH",0xE31837},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return 0xEBEBEB;
}

// Couleur d'accent par equipe CFL pour le classement (couleurs des logos, eclaircies pour les DEL).
uint32_t cflTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"BC", 0xF15623},{"CGY",0xE51937},{"EDM",0x3C9A50},{"HAM",0xFFB819},{"MTL",0x165BE6},
    {"OTT",0xD0203A},{"SSK",0x1FA060},{"TOR",0x5F8EB5},{"WPG",0x3A6FD8},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return 0xEBEBEB;
}

// Couleur moyenne des pixels colores d'un logo 20x20 (noir, blanc et gris ignores), sans eclaircir.
uint32_t logoAvgRGB(const uint16_t* lg) {
  uint32_t r = 0, g = 0, b = 0, n = 0;
  for (int i = 0; lg && i < 20 * 20; i++) {
    uint16_t v = lg[i];
    int R = (v >> 11) << 3, G = ((v >> 5) & 63) << 2, B = (v & 31) << 3;
    int mx = max(R, max(G, B)), mn = min(R, min(G, B));
    if (mx < 60 || mx - mn < 50) continue;
    r += R; g += G; b += B; n++;
  }
  return n ? (r / n) << 16 | (g / n) << 8 | (b / n) : 0xEBEBEB;
}
// Couleur par equipe PWHL (classement, animation victoire) : couleurs officielles des 6 equipes d'origine,
// sinon couleur moyenne des pixels colores du logo, sans eclaircir (eclaircie, la Victoire tournait au rose).
uint32_t pwhlTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"MTL",0xA6192E},{"TOR",0x307FE2},{"BOS",0x2EA05A},{"OTT",0xC8102E},{"NY",0x00B2A9},{"MIN",0x8A5CC8},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return logoAvgRGB(pwhlLogoByAbbrev(ab));
}
// 8.6.0 : AHL, pas de table : couleur moyenne du logo (HSK, gris et blanc, sort en blanc casse).
// Logo AHL a afficher : l'alternatif si l'equipe est cochee (cfgAltAHL), sinon le regulier.
const uint16_t* ahlLogo(const char* ab) {
  const uint16_t* alt = altListHas(cfgAltAHL, ab) ? ahlAltLogoByAbbrev(ab) : nullptr;
  return alt ? alt : ahlLogoByAbbrev(ab);
}
uint32_t ahlTeamRGB(const char* ab) { return logoAvgRGB(ahlLogoByAbbrev(ab)); }
uint32_t lhjmqTeamRGB(const char* ab) { return logoAvgRGB(lhjmqLogoByAbbrev(ab)); }   // 9.3.0 : idem

// Classement PWHL : diapositive sl -> conference Est puis Ouest, 3 equipes par diapositive (rang en gris).
static void drawStandHT(int px, const StandConfPWHL& d, int sl, uint32_t (*teamRGB)(const char*));
void drawStandingsPWHL(int px, int sl) {
  int c = 0, s0 = (standConfPWHL[0].n + 2) / 3;
  if (sl >= s0) { c = 1; sl -= s0; }
  drawStandHT(px, standConfPWHL[c], sl, pwhlTeamRGB);
}
// 8.6.0 : AHL, une diapositive par division (Atl, Nord, Cent, Pac) : les 3 premiers, comme la LNH.
void drawStandingsAHL(int px, int di) { drawStandHT(px, standDivAHL[di], 0, ahlTeamRGB); }
// 9.3.0 : LHJMQ, comme la PWHL : Est puis Ouest, 3 equipes par diapositive.
void drawStandingsLHJMQ(int px, int sl) {
  int c = 0, s0 = (standConfLHJMQ[0].n + 2) / 3;
  if (sl >= s0) { c = 1; sl -= s0; }
  drawStandHT(px, standConfLHJMQ[c], sl, lhjmqTeamRGB);
}
static void drawStandHT(int px, const StandConfPWHL& d, int sl, uint32_t (*teamRGB)(const char*)) {
  uint16_t white = C(255, 255, 255), grey = C(140, 140, 140);
  dma->setTextSize(1);
  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);
  dma->setTextColor(grey);
  dma->setCursor(px + 62 - 18, 0);
  dma->print("PTS");
  for (int k = 0; k < 3; k++) {
    int r = sl * 3 + k;
    if (r >= d.n) break;
    int y = 8 + k * 8;
    dma->setTextColor(grey);
    dma->setCursor(px + 2, y);
    dma->print(r + 1);
    uint32_t rgb = teamRGB(d.teams[r].abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + (d.n >= 10 ? 16 : 10), y);   // 9.3.0 : rang a 2 chiffres (LHJMQ 10e) chevauchait le code
    dma->print(d.teams[r].abbr);
    char pts[5];
    snprintf(pts, sizeof(pts), "%d", d.teams[r].pts);
    dma->setTextColor(white);
    dma->setCursor(px + 62 - (int)strlen(pts) * 6, y);
    dma->print(pts);
  }
}

// Couleur principale par equipe EPL pour le classement (eclaircie pour les DEL quand elle est trop foncee :
// bleus marine, bordeaux). Code inconnu (equipe promue) -> blanc casse.
uint32_t eplTeamRGB(const char* ab) {
  struct Entry { const char* a; uint32_t rgb; };
  static const Entry kColors[] = {
    {"ARS",0xEF0107},{"AVL",0xC0306A},{"BHA",0x2E7FE0},{"BOU",0xDA291C},{"BRE",0xE30613},
    {"CHE",0x2F6FD8},{"COV",0x59CBE8},{"CRY",0x3A6FD0},{"EVE",0x3366E0},{"FUL",0xFFFFFF},
    {"HUL",0xF5A12D},{"IPS",0x3A72E0},{"LEE",0xFFFFFF},{"LIV",0xE0203C},{"MAN",0xDA291C},
    {"MNC",0x6CABDD},{"NEW",0xFFFFFF},{"NFO",0xE53233},{"SUN",0xEB172B},{"TOT",0x6E86D8},
  };
  for (auto &e : kColors) if (strcmp(e.a, ab)==0) return e.rgb;
  return 0xEBEBEB;
}

// ====================== BLIT LOGO (16x16) ======================
void drawLogo(int xo, int yo, const uint16_t* logo) {
  if (!logo) { dma->drawRect(xo, yo, MLB_LOGO_W, MLB_LOGO_H, C(40, 40, 40)); return; }
  for (int y = 0; y < MLB_LOGO_H; y++)
    for (int x = 0; x < MLB_LOGO_W; x++)
      dma->drawPixel(xo + x, yo + y, logo[y * MLB_LOGO_W + x]);
}

// ====================== SCORE SOUS LE LOGO ======================
void drawScore(int colLeft, int score) {
  if (score < 0) return;
  dma->setTextColor(C(255, 255, 255));
  dma->setTextSize(1);
  // Centre sous le logo 16px
  int x = (score < 10) ? colLeft + 5   // 1 chiffre (6px) : centre
                        : colLeft + 2;  // 2 chiffres (12px) : centre
  dma->setCursor(x, 22);
  dma->print(score);
}

// ====================== LOSANGE (BUT) ======================
void drawBase(int cx, int cy, bool occupied) {
  uint16_t fill = C(255, 255, 255);
  uint16_t empt = C(90, 90, 90);
  int r = 3;
  if (occupied) {
    dma->fillTriangle(cx, cy - r, cx - r, cy, cx + r, cy, fill);
    dma->fillTriangle(cx, cy + r, cx - r, cy, cx + r, cy, fill);
  } else {
    dma->drawLine(cx, cy - r, cx - r, cy, empt);
    dma->drawLine(cx - r, cy, cx, cy + r, empt);
    dma->drawLine(cx, cy + r, cx + r, cy, empt);
    dma->drawLine(cx + r, cy, cx, cy - r, empt);
  }
}

// ====================== CENTRE : LIVE (colonne centrale du panneau) ======================
void drawCenterLive(int px, const Game& g) {
  uint16_t amber = C(239, 159, 39);
  // Manche : fleche + numero
  if (g.topInning) dma->fillTriangle(px + 22, 6, px + 26, 6, px + 24, 2, amber);
  else             dma->fillTriangle(px + 22, 2, px + 26, 2, px + 24, 6, amber);
  dma->setTextSize(1);
  dma->setTextColor(amber);
  dma->setCursor(px + 29, 0);
  dma->print(g.inning);

  // Buts (losange), centre x = px+32
  drawBase(px + 32, 12, g.b2);   // 2e (haut)
  drawBase(px + 38, 18, g.b1);   // 1er (droite)
  drawBase(px + 26, 18, g.b3);   // 3e (gauche)

  // Retraits : 3 carres en bas
  uint16_t empt = C(90, 90, 90);
  for (int i = 0; i < 3; i++) {
    int x = px + 25 + i * 6;
    if (i < g.outs) dma->fillRect(x, 25, 4, 4, amber);
    else            dma->drawRect(x, 25, 4, 4, empt);
  }
}


// ====================== UN MATCH SUR UN PANNEAU (64x32) ======================
void drawPanel(int px, const Game& g) {
  // Mise en page "a venir" (heure en bas) UNIQUEMENT pour un match pas encore
  // commence et sans retard/report. En direct, termine, ou
  // retard/pluie/suspendu/reporte : mise en page ORIGINALE inchangee (logos
  // 16x16 a px+2/px+46) - demande explicitement de ne pas toucher a ces cas-la.
  //
  // Les logos sont maintenant dessines nativement en 16x16 (drawLogo), aux
  // memes coordonnees px+2/px+46 que le direct/termine, plutot qu'agrandis
  // en 20x20 via drawLogoNHLScaled : ce agrandissement nearest-neighbor
  // (ratio non entier 20/16) dupliquait une colonne/rangee source sur quatre
  // de facon irreguliere et deformait legerement le logo. Natif partout =
  // toujours le meme rendu net, quel que soit l'etat du match.
  bool scheduled = (g.state == 0 && g.delayState == 0);

  if (scheduled) {
    const uint16_t* awayLogo;
    const uint16_t* homeLogo;
    if (g.allStar == 1)      { awayLogo = LOGO_AL; homeLogo = LOGO_NL; }
    else if (g.allStar == 2) { awayLogo = LOGO_NL; homeLogo = LOGO_AL; }
    else                     { awayLogo = mlbLogoById(g.awayId); homeLogo = mlbLogoById(g.homeId); }
    drawLogo(px + 2,  0, awayLogo);
    drawLogo(px + 46, 0, homeLogo);
    drawClockNFL(px, g.timeStr, C(120, 120, 120));  // (l'API renvoie parfois 0-0 avant le debut, trompeur)
    return;
  }

  if (g.allStar == 1) {          // away = Ligue Americaine, home = Ligue Nationale
    drawLogo(px + 2,  0, LOGO_AL);
    drawLogo(px + 46, 0, LOGO_NL);
  } else if (g.allStar == 2) {   // away = Ligue Nationale, home = Ligue Americaine
    drawLogo(px + 2,  0, LOGO_NL);
    drawLogo(px + 46, 0, LOGO_AL);
  } else {
    drawLogo(px + 2,  0, mlbLogoById(g.awayId));   // visiteur : 2px du bord gauche
    drawLogo(px + 46, 0, mlbLogoById(g.homeId));   // local    : 2px du bord droit
  }

  if (g.delayState != 0) {
    // Retard/pluie/suspension/report : prend le pas sur l'affichage normal.
    // Pas d'accent (E au lieu de E-accent) - la police embarquee ne gere pas l'UTF-8.
    const char* txt;
    switch (g.delayState) {
      case 1:  txt = T("RETARD", "LATE");           break;
      case 2:  txt = T("PLUIE", "RAIN");             break;
      case 3:  txt = T("SUSPENDU", "SUSPENDED");     break;
      case 4:  txt = T("REPORTE", "POSTPONED");      break;
      default: txt = "";                             break;
    }
    uint16_t col = C(255, 200, 60);
    // Le statut va EN BAS du panneau (comme "Fin"/l'heure), sous les logos :
    // centre a y=12 il chevauchait les logos 16x16 (RETARD, SUSPENDU...).
    bool hasScores = (g.state == 1);   // match deja commence, en pause -> le score reste utile
    if (hasScores) {
      drawScore(px + 2,  g.awayScore);
      drawScore(px + 46, g.homeScore);
    }
    if (hasScores && (int)strlen(txt) * 6 > 30) {
      // Texte long + pointages affiches a la meme hauteur : police 3x5 TomThumb
      // (4px/caractere) pour ne pas toucher les pointages (ex. SUSPENDU = 32px).
      dma->setFont(&TomThumb);
      dma->setTextColor(col);
      int16_t bx, by; uint16_t bw, bh;
      dma->getTextBounds(txt, 0, 29, &bx, &by, &bw, &bh);
      dma->setCursor(px + 32 - (int)bw / 2, 29);   // police GFX : y = ligne de base
      dma->print(txt);
      dma->setFont();                               // retour a la police normale (obligatoire)
    } else {
      drawClockNFL(px, txt, col);                   // en bas, textSize 1
    }
  } else if (g.state == 1) {            // EN COURS : score + situation (manche, buts, retraits)
    drawScore(px + 2,  g.awayScore);
    drawScore(px + 46, g.homeScore);
    drawCenterLive(px, g);
  } else if (g.state == 2) {     // TERMINE : score + "Fin" (en bas, comme NFL/NHL)
    drawScore(px + 2,  g.awayScore);
    drawScore(px + 46, g.homeScore);
    drawClockNFL(px, T("Fin", "Final"), C(120, 120, 120));
  }
}

// Texte "AUCUN / MATCH" commun aux 6 sports : 2 lignes a px+31 ("MATCH" finit a
// px+60), a droite de la zone logo commune 28x28 (px+1..px+28, rangees 2-29).
static void drawNoGameText(int px) {
  dma->setTextSize(1);
  dma->setTextColor(C(120, 120, 120));
  dma->setCursor(px + 31, 8);  dma->print(T("AUCUN", "NO"));
  dma->setCursor(px + 31, 16); dma->print(T("MATCH", "GAME"));
}

// Blit generique d'une image RGB565 de w x h pixels.
static void blit565(int xo, int yo, const uint16_t* img, int w, int h) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      dma->drawPixel(xo + x, yo + y, img[y * w + x]);
}

// MLB "aucun match" : sans favori, logo MLB generique 26x14 (rangees 9-22) ; sinon le
// logo 16x16 natif du favori, centre dans la zone 28x28.
void drawNoGame(int px) {
  if (cfgFavTeam == 0) blit565(px + 2, 9, LOGO_MLB, LOGO_MLB_W, LOGO_MLB_H);
  else                 drawLogo(px + 7, 8, mlbLogoById(cfgFavTeam));
  drawNoGameText(px);
}

// ====================== METEO : pictogrammes animes ======================
#define WX_SUN 0
#define WX_MOON 1
#define WX_PARTLY 2
#define WX_CLOUD 3
#define WX_RAIN 4
#define WX_SNOW 5
#define WX_STORM 6

// Categories selon les codes WMO d'Open-Meteo (current.weather_code) :
// 0 degage, 1 surtout degage, 2 partiellement nuageux, 3 couvert, 45/48 brouillard,
// 51-57 bruine, 61-67 pluie, 71-77 neige, 80-82 averses, 85-86 averses de neige,
// 95-99 orage.
int wxCategory(int code, bool day) {
  if (code == 0 || code == 1) return day ? WX_SUN : WX_MOON;
  if (code == 2) return WX_PARTLY;
  if (code == 3) return WX_CLOUD;
  if (code == 45 || code == 48) return WX_CLOUD;     // brouillard
  if (code >= 51 && code <= 67) return WX_RAIN;      // bruine + pluie (+ verglacante)
  if (code >= 71 && code <= 77) return WX_SNOW;      // neige, grains de neige
  if (code >= 80 && code <= 82) return WX_RAIN;      // averses
  if (code == 85 || code == 86) return WX_SNOW;      // averses de neige
  if (code >= 95 && code <= 99) return WX_STORM;     // orage
  return WX_CLOUD;
}

void drawSun(int cx, int cy, uint16_t f) {
  uint16_t y = C(255, 210, 0);
  int L = 5, e = 2 + (f % 2);                 // rayons qui pulsent
  dma->drawLine(cx, cy - L, cx, cy - L - e, y);
  dma->drawLine(cx, cy + L, cx, cy + L + e, y);
  dma->drawLine(cx - L, cy, cx - L - e, cy, y);
  dma->drawLine(cx + L, cy, cx + L + e, cy, y);
  dma->drawLine(cx - 4, cy - 4, cx - 4 - e, cy - 4 - e, y);
  dma->drawLine(cx + 4, cy - 4, cx + 4 + e, cy - 4 - e, y);
  dma->drawLine(cx - 4, cy + 4, cx - 4 - e, cy + 4 + e, y);
  dma->drawLine(cx + 4, cy + 4, cx + 4 + e, cy + 4 + e, y);
  dma->fillCircle(cx, cy, 3, y);
}

void drawMoon(int cx, int cy, int r = 5) {
  uint16_t m = C(235, 238, 250);   // blanc/argente
  dma->fillCircle(cx, cy, r, m);
  dma->fillCircle(cx + (r * 3) / 5, cy - (r * 2) / 5, r, C(0, 0, 0));
}

void drawCloud(int cx, int cy, int scalePct = 100, bool withBlueLine = true) {
  uint16_t w = C(215, 230, 245);
  uint16_t b = C(120, 160, 220);
  auto sc = [scalePct](int v) { int r = (v * scalePct) / 100; return (v != 0 && r == 0) ? (v > 0 ? 1 : -1) : r; };
  dma->fillCircle(cx + sc(-4), cy + sc(1), sc(3), w);
  dma->fillCircle(cx + sc(1),  cy + sc(-2), sc(4), w);
  dma->fillCircle(cx + sc(5),  cy + sc(1), sc(3), w);
  dma->fillRect(cx + sc(-6), cy + sc(1), sc(13), sc(3), w);
  if (withBlueLine) dma->drawLine(cx + sc(-5), cy + sc(4), cx + sc(6), cy + sc(4), b);  // dessous bleute (omis pour les mini-nuages)
}

void drawPartly(int cx, int cy, uint16_t f, bool day) {
  if (day) drawSun(cx + 3, cy - 3, f);
  else     drawMoon(cx + 3, cy - 8, 3);
  drawCloud(cx - 1, cy + 2);
}

void drawRain(int cx, int cy, uint16_t f) {
  drawCloud(cx, cy - 3);
  uint16_t d = C(60, 140, 240);
  for (int i = 0; i < 3; i++) {
    int x = cx - 4 + i * 4;
    int y = cy + 3 + ((f + i * 2) % 4);
    dma->drawLine(x, y, x, y + 2, d);
  }
}

void drawSnow(int cx, int cy, uint16_t f) {
  drawCloud(cx, cy - 3);
  uint16_t s = C(190, 225, 255);              // bleu poudre
  for (int i = 0; i < 3; i++) {
    int x = cx - 4 + i * 4;
    int y = cy + 4 + ((f + i * 2) % 5);
    dma->drawPixel(x, y, s);
    dma->drawPixel(x - 1, y, s); dma->drawPixel(x + 1, y, s);
    dma->drawPixel(x, y - 1, s); dma->drawPixel(x, y + 1, s);
  }
}

void drawStorm(int cx, int cy, uint16_t f) {
  drawCloud(cx, cy - 3);
  if (f % 2) {                                // eclair qui clignote
    uint16_t y = C(255, 220, 0);
    dma->drawLine(cx,     cy + 3, cx - 2, cy + 6, y);
    dma->drawLine(cx - 2, cy + 6, cx + 1, cy + 6, y);
    dma->drawLine(cx + 1, cy + 6, cx - 1, cy + 9, y);
  }
}

void drawWxIcon(int cx, int cy, int cat) {
  switch (cat) {
    case WX_SUN:    drawSun(cx, cy, animFrame);    break;
    case WX_MOON:   drawMoon(cx, cy);              break;
    case WX_PARTLY: drawPartly(cx, cy, animFrame, wxIsDay); break;
    case WX_RAIN:   drawRain(cx, cy, animFrame);   break;
    case WX_SNOW:   drawSnow(cx, cy, animFrame);   break;
    case WX_STORM:  drawStorm(cx, cy, animFrame);  break;
    default:        drawCloud(cx, cy);             break;
  }
}

// ====================== CLASSEMENT (un panneau 64x32) ======================
// Titre (blanc) + les 3 PREMIERS de la division : abreviation dans la couleur
// officielle de l'equipe (a gauche), difference (games behind) en blanc (droite).
void drawStandingsMLB(int px, int di) {
  StandDiv& d = standDiv[di];
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);

  // Titre de division (blanc), rangee du haut
  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);

  // 3 premieres equipes (rangs 1-3), format "ABR ... DIFF"
  int shown = (d.n < 3) ? d.n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;   // rangees 8, 16, 24

    // Abreviation dans la couleur officielle de l'equipe
    uint32_t rgb = mlbTeamRGB(d.teams[k].id);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(d.teams[k].abbr);

    // Diff (games behind) en BLANC, alignee a droite du panneau (64px)
    const char* diff = (d.teams[k].gb[0] == '-' && d.teams[k].gb[1] == 0) ? "--" : d.teams[k].gb;
    int wpx = strlen(diff) * 6;                 // largeur du texte (6px/caractere)
    dma->setTextColor(white);
    dma->setCursor(px + 62 - wpx, y);           // colle a droite (marge 2px)
    dma->print(diff);
  }
}

// ====================== CLASSEMENT NHL (un panneau 64x32) ======================
void drawStandingsNHL(int px, int di) {
  StandDivNHL& d = standDivNHL[di];
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);
  uint16_t grey  = C(140, 140, 140);

  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);

  const char* hdr = "PTS";
  int hw = strlen(hdr) * 6;
  dma->setTextColor(grey);
  dma->setCursor(px + 62 - hw, 0);
  dma->print(hdr);

  int shown = (d.n < 3) ? d.n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;
    uint32_t rgb = nhlTeamRGB(d.teams[k].abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(d.teams[k].abbr);

    char pts[4];
    snprintf(pts, sizeof(pts), "%d", d.teams[k].pts);
    int wpx = strlen(pts) * 6;
    dma->setTextColor(white);
    dma->setCursor(px + 62 - wpx, y);
    dma->print(pts);
  }
}

// ====================== CLASSEMENT NFL (un panneau 64x32) ======================
void drawStandingsNFL(int px, int di) {
  StandDivNFL& d = standDivNFL[di];
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);

  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);

  // 3 rangees max (comme MLB/NHL) : une 4e a y=32 sortirait du panneau
  // (0-31 valide) - la division NFL complete a 4 equipes, la derniere
  // n'est donc jamais montree ici, meme compromis que les autres sports.
  int shown = (d.n < 3) ? d.n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;
    uint32_t rgb = nflTeamRGB(d.teams[k].abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(d.teams[k].abbr);

    char pct[6];
    snprintf(pct, sizeof(pct), ".%03d", d.teams[k].pct1000);
    int wpx2 = strlen(pct) * 6;
    dma->setTextColor(white);
    dma->setCursor(px + 62 - wpx2, y);
    dma->print(pct);
  }
}

// Classement NBA : une division par diapositive (3 premieres equipes, comme
// les autres sports : 4 rangees de 8 px = titre + 3 equipes). Colonne de droite :
// bilan victoires-defaites ("12-5").
void drawStandingsNBA(int px, int di) {
  if (di < 0 || di > 5) return;
  StandDivNBA& d = standDivNBA[di];
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);
  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);
  int shown = (d.n < 3) ? d.n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;
    uint32_t rgb = nbaTeamRGB(d.teams[k].abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(d.teams[k].abbr);
    char rec[8];
    snprintf(rec, sizeof(rec), "%d-%d", d.teams[k].w, d.teams[k].l);
    dma->setTextColor(white);
    dma->setCursor(px + 62 - (int)strlen(rec) * 6, y);
    dma->print(rec);
  }
}

// Classement CFL : une division par diapositive (0 Est, 1 Ouest), les 3 premiers = places en series.
// Colonne de droite : victoires-defaites ("-N" ajoute s'il y a des matchs nuls).
void drawStandingsCFL(int px, int di) {
  if (di < 0 || di > 1) return;
  StandDivCFL& d = standDivCFL[di];
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);
  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(cfgLang == 0 ? d.title : d.titleEn);
  int shown = (d.n < 3) ? d.n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;
    uint32_t rgb = cflTeamRGB(d.teams[k].abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(d.teams[k].abbr);
    char rec[12];
    if (d.teams[k].t) snprintf(rec, sizeof(rec), "%d-%d-%d", d.teams[k].w, d.teams[k].l, d.teams[k].t);
    else              snprintf(rec, sizeof(rec), "%d-%d", d.teams[k].w, d.teams[k].l);
    dma->setTextColor(white);
    dma->setCursor(px + 62 - (int)strlen(rec) * 6, y);
    dma->print(rec);
  }
}

// ====================== CLASSEMENT MENEURS / MEILLEURS 2e (WILD CARD) ======================
// Entierement DERIVE des donnees deja recuperees par fetchStandings() :
// aucun appel reseau supplementaire (le reseau est le point faible de ce
// projet, on evite d'en rajouter).
//   lg   : 0 = Americaine (standDiv 0-2), 1 = Nationale (standDiv 3-5)
//   mode : 0 = meneurs de division (rang 1 de chaque division)
//          1 = meilleurs 2e / wild card (tous les autres, tries par %)
// NOTE : tout le calcul est INTERNE a drawStandingsWC() et sa signature
// n'utilise que des int. L'IDE Arduino genere automatiquement les prototypes
// de fonctions EN HAUT du fichier, avant les declarations de struct : une
// fonction dont la signature contient StandTeam/WcRow provoquait une erreur
// de compilation ("does not name a type").
void drawStandingsWC(int px, int lg, int mode) {
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);

  const char* title;
  if (mode == 0) title = (lg == 0) ? T("AL MENEURS", "AL LEADERS")
                                   : T("NL MENEURS", "NL LEADERS");
  else           title = (lg == 0) ? T("AL 2e", "AL WILD")
                                   : T("NL 2e", "NL WILD");
  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(title);

  // --- Calcul interne (voir NOTE ci-dessus sur les prototypes Arduino) ---
  struct WcRow { const StandTeam* t; int pct; };
  WcRow all[15];
  int n = 0;
  int base = lg * 3;
  for (int d = 0; d < 3; d++) {
    StandDiv& div = standDiv[base + d];
    int start = (mode == 0) ? 0 : 1;              // meneurs = rang 1 ; wild card = rangs 2+
    int end   = (mode == 0) ? 1 : div.n;
    for (int k2 = start; k2 < end && k2 < 5; k2++) {
      if (k2 >= div.n || n >= 15) break;
      StandTeam& st = div.teams[k2];
      int g = st.w + st.l;
      all[n].t = &st;
      all[n].pct = (g > 0) ? (st.w * 1000) / g : 0;   // ex: .596 -> 596
      n++;
    }
  }
  // Tri decroissant par pourcentage de victoires (insertion : n <= 15, trivial)
  for (int i = 1; i < n; i++) {
    WcRow key = all[i];
    int j = i - 1;
    while (j >= 0 && all[j].pct < key.pct) { all[j + 1] = all[j]; j--; }
    all[j + 1] = key;
  }
  WcRow* rows = all;
  int shown = (n < 3) ? n : 3;
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;

    // Abreviation dans la couleur de l'equipe
    const char* label = rows[k].t->abbr;
    uint32_t rgb = mlbTeamRGB(rows[k].t->id);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 2, y);
    dma->print(label);

    // Pourcentage de victoires format ".596", aligne a droite
    char pct[6];
    snprintf(pct, sizeof(pct), ".%03d", rows[k].pct);
    int wpx = strlen(pct) * 6;
    dma->setTextColor(white);
    dma->setCursor(px + 62 - wpx, y);
    dma->print(pct);
  }
}

// ====================== NHL : COURSE AUX SERIES (WILD CARD) ======================
// Format NHL : 8 qualifies par conference = les 3 premiers de chaque division
// (6 places) + 2 wild cards pris dans le reste de la conference, classes par
// POINTS (pas par pourcentage comme au baseball).
//   conf : 0 = Est (Atlantique + Metropolitaine), 1 = Ouest (Centrale + Pacifique)
// Affiche les 2 detenteurs des places wild card + la 1re equipe EXCLUE
// (en gris) : c'est la ligne de coupure, la vraie info de la course.
// Comme cote MLB, tout est DERIVE de fetchStandingsNHL() - aucun fetch de plus.
// Signature en int seulement (prototypes Arduino generes avant les structs).
void drawWildCardNHL(int px, int conf) {
  dma->setTextSize(1);
  uint16_t white = C(255, 255, 255);
  uint16_t grey  = C(120, 120, 120);

  dma->setTextColor(white);
  dma->setCursor(px + 2, 0);
  dma->print(conf == 0 ? T("EST WC", "EAST WC") : T("OUEST WC", "WEST WC"));

  // --- Calcul interne : pool = equipes classees 4e et + dans les 2 divisions ---
  struct WcNhl { const StandTeamNHL* t; int pts; };
  WcNhl pool[16];
  int n = 0;
  for (int i = 0; i < 2; i++) {
    StandDivNHL& d = standDivNHL[conf * 2 + i];
    for (int k = 3; k < d.n && k < 8; k++) {      // rangs 4+ : les 3 premiers sont deja qualifies
      if (n >= 16) break;
      pool[n].t = &d.teams[k];
      pool[n].pts = d.teams[k].pts;
      n++;
    }
  }
  // Tri decroissant par points (insertion : n <= 16)
  for (int i = 1; i < n; i++) {
    WcNhl key = pool[i];
    int j = i - 1;
    while (j >= 0 && pool[j].pts < key.pts) { pool[j + 1] = pool[j]; j--; }
    pool[j + 1] = key;
  }

  int shown = (n < 3) ? n : 3;                    // 2 places wild card + 1re exclue
  for (int k = 0; k < shown; k++) {
    int y = 8 + k * 8;
    bool isIn = (k < 2);                          // les 2 premiers detiennent les places
    if (isIn) {
      uint32_t rgb = nhlTeamRGB(pool[k].t->abbr);
      dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    } else {
      dma->setTextColor(grey);                    // 1re equipe exclue : gris = sous la ligne
    }
    dma->setCursor(px + 2, y);
    dma->print(pool[k].t->abbr);

    char pts[4];
    snprintf(pts, sizeof(pts), "%d", pool[k].pts);
    int wpx = strlen(pts) * 6;
    dma->setTextColor(isIn ? white : grey);
    dma->setCursor(px + 62 - wpx, y);
    dma->print(pts);
  }
}

// Paire de panneaux de la course NHL : slot 0 = qualifies d'office (3 premiers
// d'une division, en rotation sur les 4), slot 1 = course wild card de la
// conference correspondante -> les deux panneaux restent coherents entre eux.
void drawRaceNHL(int px, int div, int slot) {
  if (slot == 0) drawStandingsNHL(px, div);
  else           drawWildCardNHL(px, (div <= 1) ? 0 : 1);
}

// Classement combine : alterne MLB/NHL selon les sports actifs. "offset"
// permet a 2-3 panneaux simultanes de montrer des divisions differentes
// plutot que de repeter la meme (meme principe que le fallback MLB existant).
// Divisions de classement DEJA affichees dans le rendu en cours (cle = sport*16 + slot).
// Bug reel : le panneau NHL (sans match -> son classement, drawStandingsSport) et un
// panneau libre (drawStandingsCombined, offset 0) lisaient le MEME compteur
// combinedStandRot -> quand seul le classement NHL est actif, les deux montraient
// toujours la meme division. renderUnified() remet ce compteur a zero a chaque rendu.
int standShown[10];
int standShownN = 0;
// Cle unique d'une division/diapositive de classement (MLB 0-5, NHL 16+, NFL 32+, NBA 48+, NCAA 64, CFL 80+, EPL 96+,
// PWHL 112+, AHL 128+, LHJMQ 144+).
static int standKeyOf(int c, int nM, int nH, int nF, int nB, int nN, int nC, int nE, int nP, int nA) {
  if (c < nM) return c;
  if (c < nM + nH) return 16 + (c - nM);
  if (c < nM + nH + nF) return 32 + (c - nM - nH);
  if (c < nM + nH + nF + nB) return 48 + (c - nM - nH - nF);
  if (c < nM + nH + nF + nB + nN) return 64;
  if (c < nM + nH + nF + nB + nN + nC) return 80 + (c - nM - nH - nF - nB - nN);
  if (c < nM + nH + nF + nB + nN + nC + nE) return 96 + (c - nM - nH - nF - nB - nN - nC);
  if (c < nM + nH + nF + nB + nN + nC + nE + nP) return 112 + (c - nM - nH - nF - nB - nN - nC - nE);
  if (c < nM + nH + nF + nB + nN + nC + nE + nP + nA) return 128 + (c - nM - nH - nF - nB - nN - nC - nE - nP);
  return 144 + (c - nM - nH - nF - nB - nN - nC - nE - nP - nA);
}
bool standIsShown(int key) {
  for (int i = 0; i < standShownN; i++) if (standShown[i] == key) return true;
  return false;
}
void standMarkShown(int key) {
  if (standShownN < 10) standShown[standShownN++] = key;
}

// Renvoie le nombre de positions SAUTEES (divisions deja affichees ailleurs) :
// l'appelant avance son offset d'autant pour que le panneau libre suivant ne
// retombe pas sur la meme division.
int drawStandingsCombined(int px, int offset) {
  // Chaque sport contribue un nombre de "slots" a la rotation, TOUS derives
  // de idx seul (aucun compteur separe type standRot/combinedStandRot%4 a
  // l'interieur des sous-fonctions) - sinon deux compteurs qui avancent a
  // des rythmes differents se recoupent sur un sous-ensemble fige au lieu de
  // couvrir tout le cycle (bug reel, vu sur le vrai panneau : "AL meneurs et
  // NL 2e seulement", "CENT. et OUEST WC seulement").
  //   Normal   : MLB = 6 slots (1/division), NHL = 4 slots (1/division),
  //              NFL = 8 slots (1/division, pas de mode wild card pour l'instant)
  //   Wild card: MLB = 4 slots (AL-meneurs, AL-2e, NL-meneurs, NL-2e)
  //              NHL = 8 slots (par division : qualifies, course WC de sa
  //              conference - la course WC repasse donc 2x par conference,
  //              sans consequence, juste une repetition douce)
  int nMlb = (cfgSportMLB && standValid    && cfgShowStandMLB) ? (cfgWildCard    ? 4 : 6) : 0;
  int nNhl = (cfgSportNHL && standValidNHL && cfgShowStandNHL) ? (cfgWildCardNHL ? 8 : 4) : 0;
  int nNfl = (cfgSportNFL && standValidNFL && cfgShowStandNFL) ? 8 : 0;
  int nNba  = (cfgSportNBA  && standValidNBA   && cfgShowStandNBA)  ? 6 : 0;
  int nNcaa = (cfgSportNCAA && rankValidNCAA   && cfgShowStandNCAA) ? 1 : 0;
  int nCfl  = (cfgSportCFL  && standValidCFL   && cfgShowStandCFL)  ? 2 : 0;
  int nEpl  = (cfgSportEPL  && standValidEPL   && cfgShowStandEPL)  ? eplStandSlides() : 0;
  int nPwhl = (cfgSportPWHL && standValidPWHL  && cfgShowStandPWHL) ? pwhlStandSlides() : 0;
  int nAhl  = (cfgSportAHL  && standValidAHL   && cfgShowStandAHL)  ? 4 : 0;
  int nQm   = (cfgSportLHJMQ && standValidLHJMQ && cfgShowStandLHJMQ) ? lhjmqStandSlides() : 0;
  int total = nMlb + nNhl + nNfl + nNba + nNcaa + nCfl + nEpl + nPwhl + nAhl + nQm;
  if (total == 0) {                         // 4.2.0 : rien a montrer -> la meteo (une fois), plutot que "aucun match"
    if (wxPanelCount == 0 && !cfgForceWeather) { drawWeatherClock(px); wxPanels[wxPanelCount++] = px; }
    else drawEmptySlot(px, "-");
    return 0;
  }
  int idx = (combinedStandRot + offset) % total;
  int skipped = 0;
  (void)nEpl;
  for (int t = 0; t < total; t++) {          // saute ce qui est deja a l'ecran
    int cand = (combinedStandRot + offset + t) % total;
    int key = standKeyOf(cand, nMlb, nNhl, nNfl, nNba, nNcaa, nCfl, nEpl, nPwhl, nAhl);
    if (!standIsShown(key)) { idx = cand; skipped = t; break; }
  }                                           // tout deja affiche (1 seule division) : on garde le 1er
  {
    int key = standKeyOf(idx, nMlb, nNhl, nNfl, nNba, nNcaa, nCfl, nEpl, nPwhl, nAhl);
    standMarkShown(key);
  }
  drawStandSlot(px, idx);
  return skipped;
}
// 7.1.0 : nombre de cases de classement (memes regles que drawStandingsCombined) ; une case = un panneau.
int standTotal() {
  int nMlb = (cfgSportMLB && standValid    && cfgShowStandMLB) ? (cfgWildCard    ? 4 : 6) : 0;
  int nNhl = (cfgSportNHL && standValidNHL && cfgShowStandNHL) ? (cfgWildCardNHL ? 8 : 4) : 0;
  int nNfl = (cfgSportNFL && standValidNFL && cfgShowStandNFL) ? 8 : 0;
  int nNba  = (cfgSportNBA  && standValidNBA   && cfgShowStandNBA)  ? 6 : 0;
  int nNcaa = (cfgSportNCAA && rankValidNCAA   && cfgShowStandNCAA) ? 1 : 0;
  int nCfl  = (cfgSportCFL  && standValidCFL   && cfgShowStandCFL)  ? 2 : 0;
  int nEpl  = (cfgSportEPL  && standValidEPL   && cfgShowStandEPL)  ? eplStandSlides() : 0;
  int nPwhl = (cfgSportPWHL && standValidPWHL  && cfgShowStandPWHL) ? pwhlStandSlides() : 0;
  int nAhl  = (cfgSportAHL  && standValidAHL   && cfgShowStandAHL)  ? 4 : 0;
  int nQm   = (cfgSportLHJMQ && standValidLHJMQ && cfgShowStandLHJMQ) ? lhjmqStandSlides() : 0;
  return nMlb + nNhl + nNfl + nNba + nNcaa + nCfl + nEpl + nPwhl + nAhl + nQm;
}
// Dessine la case idx (0..standTotal()-1) du classement combine.
void drawStandSlot(int px, int idx) {
  int nMlb = (cfgSportMLB && standValid    && cfgShowStandMLB) ? (cfgWildCard    ? 4 : 6) : 0;
  int nNhl = (cfgSportNHL && standValidNHL && cfgShowStandNHL) ? (cfgWildCardNHL ? 8 : 4) : 0;
  int nNfl = (cfgSportNFL && standValidNFL && cfgShowStandNFL) ? 8 : 0;
  int nNba  = (cfgSportNBA  && standValidNBA   && cfgShowStandNBA)  ? 6 : 0;
  int nNcaa = (cfgSportNCAA && rankValidNCAA   && cfgShowStandNCAA) ? 1 : 0;
  int nCfl  = (cfgSportCFL  && standValidCFL   && cfgShowStandCFL)  ? 2 : 0;
  if (idx < nMlb) {
    if (cfgWildCard) drawStandingsWC(px, idx / 2, idx % 2);   // idx/2=ligue(AL/NL), idx%2=mode(meneurs/2e)
    else             drawStandingsMLB(px, idx);
  } else if (idx < nMlb + nNhl) {
    int k = idx - nMlb;
    if (cfgWildCardNHL) drawRaceNHL(px, k / 2, k % 2);        // k/2=division(0-3), k%2=mode(qualifies/WC)
    else                drawStandingsNHL(px, k);
  } else if (idx < nMlb + nNhl + nNfl) {
    drawStandingsNFL(px, idx - nMlb - nNhl);
  } else if (idx < nMlb + nNhl + nNfl + nNba) {
    drawStandingsNBA(px, idx - nMlb - nNhl - nNfl);
  } else if (idx < nMlb + nNhl + nNfl + nNba + nNcaa) {
    drawRankingNCAA(px);
  } else if (idx < nMlb + nNhl + nNfl + nNba + nNcaa + nCfl) {
    drawStandingsCFL(px, idx - nMlb - nNhl - nNfl - nNba - nNcaa);
  } else {
    int e = idx - nMlb - nNhl - nNfl - nNba - nNcaa - nCfl;     // EPL, PWHL, AHL puis LHJMQ (a la fin de la liste)
    int nEpl  = (cfgSportEPL && standValidEPL && cfgShowStandEPL) ? eplStandSlides() : 0;
    int nPwhl = (cfgSportPWHL && standValidPWHL && cfgShowStandPWHL) ? pwhlStandSlides() : 0;
    if (e < nEpl)              drawStandingsEPL(px, e);
    else if (e < nEpl + nPwhl) drawStandingsPWHL(px, e - nEpl);
    else if (e < nEpl + nPwhl + 4 && cfgSportAHL && standValidAHL && cfgShowStandAHL) drawStandingsAHL(px, e - nEpl - nPwhl);
    else drawStandingsLHJMQ(px, e - nEpl - nPwhl - ((cfgSportAHL && standValidAHL && cfgShowStandAHL) ? 4 : 0));
  }
}
// 8.2.2 : cases [start, start+cnt) du sport k (ordre NSPORT) dans la liste de drawStandSlot.
void standRange(int k, int& start, int& cnt) {
  int c[NSPORT] = {
    (cfgSportMLB  && standValid    && cfgShowStandMLB)  ? (cfgWildCard    ? 4 : 6) : 0,
    (cfgSportNHL  && standValidNHL && cfgShowStandNHL)  ? (cfgWildCardNHL ? 8 : 4) : 0,
    (cfgSportNFL  && standValidNFL && cfgShowStandNFL)  ? 8 : 0,
    (cfgSportNBA  && standValidNBA && cfgShowStandNBA)  ? 6 : 0,
    (cfgSportNCAA && rankValidNCAA && cfgShowStandNCAA) ? 1 : 0,
    (cfgSportCFL  && standValidCFL && cfgShowStandCFL)  ? 2 : 0,
    (cfgSportEPL  && standValidEPL && cfgShowStandEPL)  ? eplStandSlides() : 0,
    (cfgSportPWHL && standValidPWHL && cfgShowStandPWHL) ? pwhlStandSlides() : 0,
    (cfgSportAHL  && standValidAHL  && cfgShowStandAHL)  ? 4 : 0,
    (cfgSportLHJMQ && standValidLHJMQ && cfgShowStandLHJMQ) ? lhjmqStandSlides() : 0 };
  static const uint8_t POS[NSPORT] = {1, 0, 2, 3, 4, 7, 5, 6, 8, 9};   // NHL MLB NFL NBA NCAA PWHL CFL EPL AHL LHJMQ -> ordre des cases
  start = 0;
  for (int i = 0; i < POS[k]; i++) start += c[i];
  cnt = c[POS[k]];
}

// Classement d'UN SEUL sport (0=MLB, 1=NHL, 2=NFL), memes slots et memes
// fonctions de dessin que drawStandingsCombined() ci-dessus. Utilise dans
// renderUnified() quand ce sport n'a aucun match a montrer et que son toggle
// "Afficher classement" est actif : son classement remplace "AUCUN MATCH".
// Renvoie false si rien a dessiner (classement pas encore telecharge) ->
// l'appelant affiche alors "AUCUN MATCH" comme avant.
bool drawStandingsSport(int px, int sport) {
  int n = 0;
  if (sport == 0 && cfgShowStandMLB && standValid)    n = cfgWildCard    ? 4 : 6;
  if (sport == 1 && cfgShowStandNHL && standValidNHL) n = cfgWildCardNHL ? 8 : 4;
  if (sport == 2 && cfgShowStandNFL && standValidNFL) n = 8;
  if (n == 0) return false;
  int idx = combinedStandRot % n;   // une division de plus a chaque tick de rotation
  standMarkShown(sport * 16 + idx);  // le panneau libre ne repetera pas cette division
  if (sport == 0) {
    if (cfgWildCard) drawStandingsWC(px, idx / 2, idx % 2);
    else             drawStandingsMLB(px, idx);
  } else if (sport == 1) {
    if (cfgWildCardNHL) drawRaceNHL(px, idx / 2, idx % 2);
    else                drawStandingsNHL(px, idx);
  } else {
    drawStandingsNFL(px, idx);
  }
  return true;
}

// ====================== NHL : BLIT LOGO (28x28) ======================
// Choisit le logo a afficher pour une equipe NHL : l'alternatif si cette
// equipe est cochee (choix equipe par equipe, cfgAltNHL) ET qu'elle en a un,
// sinon le logo normal. Le Hometown remix (cfgRemixNHL) passe avant l'alternatif.
const uint16_t* nhlLogoForDisplay(const char* abbr) {
  if (altListHas(cfgRemixNHL, abbr)) {
    const uint16_t* rm = nhlRemixLogoByAbbrev(abbr);
    if (rm) return rm;
  }
  if (altListHas(cfgAltNHL, abbr)) {
    const uint16_t* alt = nhlAltLogoByAbbrev(abbr);
    if (alt) return alt;
  }
  return nhlLogoByAbbrev(abbr);
}

void drawLogoNHL(int xo, int yo, const uint16_t* logo) {
  if (!logo) { dma->drawRect(xo, yo, NHL_LOGO_W, NHL_LOGO_H, C(40, 40, 40)); return; }
  for (int y = 0; y < NHL_LOGO_H; y++)
    for (int x = 0; x < NHL_LOGO_W; x++)
      dma->drawPixel(xo + x, yo + y, logo[y * NHL_LOGO_W + x]);
}

// ====================== NHL : SCORE (gros, a cote du logo) ======================
void drawScoreNHL(int x, int score, bool rightAlign) {
  if (score < 0) return;
  dma->setTextSize(2);
  dma->setTextColor(C(255, 255, 255));
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", score);
  int w = strlen(buf) * 12;             // 12px/caractere a textSize(2)
  int cx = rightAlign ? (x - w) : x;
  dma->setCursor(cx, 8);
  dma->print(buf);
}

const char* nhlPeriodLabel(uint8_t period) {
  switch (period) {
    case 1: return T("1re", "1st");
    case 2: return T("2e", "2nd");
    case 3: return T("3e", "3rd");
    case 4: return T("Pro", "OT");
    case 5: return T("TB", "SO");
    default: return "-";
  }
}

// ====================== NHL : CENTRE (periode + horloge), panneau 128px ======================
void drawCenterLiveNHL(int px, const GameNHL& g) {
  uint16_t amber = C(239, 159, 39);
  dma->setTextSize(1);

  dma->setTextColor(amber);
  const char* per = nhlPeriodLabel(g.period);
  int w1 = strlen(per) * 6;
  dma->setCursor(px + 64 - w1 / 2, 2);
  dma->print(per);

  if (g.intermission) {
    // Entracte : petite police TomThumb (3x5, fournie avec Adafruit GFX), en
    // gris comme "Fin". En police normale, "Entracte" (48px) a y=20
    // chevauchait les pointages (textSize 2, rangees 8-21). Ici : ligne de
    // base y=27 -> rangees 22-26, sous les pointages ; ~32px de large centre
    // (px+48..px+79), entre les deux logos.
    const char* txt = T("Entracte", "Intermission");
    dma->setFont(&TomThumb);
    dma->setTextColor(C(120, 120, 120));
    int16_t bx, by; uint16_t bw, bh;
    dma->getTextBounds(txt, 0, 27, &bx, &by, &bw, &bh);
    dma->setCursor(px + 64 - (int)bw / 2, 27);   // police GFX : y = ligne de base
    dma->print(txt);
    dma->setFont();                               // retour a la police normale (obligatoire)
    return;
  }

  dma->setTextColor(C(255, 255, 255));
  const char* clk = g.clockStr;
  int w2 = strlen(clk) * 6;
  dma->setCursor(px + 64 - w2 / 2, 20);
  dma->print(clk);
}

void drawCenterTextNHL(int px, const char* txt, uint16_t col) {
  int w = strlen(txt) * 6;
  dma->setTextSize(1);
  dma->setTextColor(col);
  dma->setCursor(px + 64 - w / 2, 12);
  dma->print(txt);
}

// ====================== NHL : UN MATCH SUR 64px (programme/termine, pas en direct) =======
// Meme mise en page que le MLB (logos 16x16 aux coins, texte centre) - les
// logos NHL normaux (28x28) sont redimensionnes a la volee via
// drawLogoNHLScaled(), deja utilisee pour le placeholder "aucun match".
// Utilisee uniquement quand le match n'est PAS en direct (voir renderUnified) :
// 1 seul panneau au lieu de 2, le 128px complet restant reserve au direct.
// Logo NHL a 20x20 pour le format compact : natif (net, sans reduction a la
// volee) pour le logo normal ; repli sur l'ancien logo alternatif 28x28
// reduit si l'equipe est cochee dans "Logos alternatifs"
// (l'alternatif n'a pas ete regenere nativement a 20x20, seul le normal l'a
// ete - regenerer les 21 logos alternatifs serait un chantier separe).
// Reduction par MOYENNE DE SURFACE (box filter) d'un logo carre RGB565
// srcSize -> dstSize. Contrairement au plus-proche-voisin de
// drawLogoNHLScaled() (qui saute des pixels : traits fins disparus, bords en
// escalier), chaque pixel de sortie tient compte de TOUS les pixels source
// qu'il recouvre. Le noir (fond) est traite comme "transparent" : on moyenne
// la couleur des pixels allumes seulement, puis on l'attenue selon la
// couverture (avec un gamma 0.55 pour garder les traits fins lumineux, sinon
// ils se diluent dans le noir). Tres leger : calcul entier + 1 powf/pixel.
void drawLogoNHLArea(int xo, int yo, const uint16_t* src, int srcSize, int dstSize) {
  if (!src) { dma->drawRect(xo, yo, dstSize, dstSize, C(40, 40, 40)); return; }
  // Unite : 1 pixel source = dstSize unites ; 1 pixel destination = srcSize unites.
  const int total = srcSize * srcSize;
  for (int y = 0; y < dstSize; y++) {
    int y0 = y * srcSize, y1 = y0 + srcSize;                 // plage verticale (unites)
    int sy0 = y0 / dstSize, sy1 = (y1 - 1) / dstSize;
    for (int x = 0; x < dstSize; x++) {
      int x0 = x * srcSize, x1 = x0 + srcSize;
      int sx0 = x0 / dstSize, sx1 = (x1 - 1) / dstSize;
      long r = 0, g = 0, b = 0, nb = 0;                      // nb = poids des pixels non noirs
      for (int sy = sy0; sy <= sy1; sy++) {
        int oy = min(y1, (sy + 1) * dstSize) - max(y0, sy * dstSize);
        for (int sx = sx0; sx <= sx1; sx++) {
          int ox = min(x1, (sx + 1) * dstSize) - max(x0, sx * dstSize);
          uint16_t p = src[sy * srcSize + sx];
          if (p == 0) continue;
          int w = ox * oy;
          nb += w;
          r += (long)w * ((p >> 11) & 31);
          g += (long)w * ((p >> 5) & 63);
          b += (long)w * (p & 31);
        }
      }
      uint16_t out = 0;
      if (nb > 0) {
        float k = powf((float)nb / (float)total, 0.55f) / (float)nb;   // couleur moyenne x attenuation
        int pr = (int)(r * k + 0.5f), pg = (int)(g * k + 0.5f), pb = (int)(b * k + 0.5f);
        if (pr > 31) pr = 31;
        if (pg > 63) pg = 63;
        if (pb > 31) pb = 31;
        out = (uint16_t)((pr << 11) | (pg << 5) | pb);
      }
      dma->drawPixel(xo + x, yo + y, out);
    }
  }
}

void drawNhlTeam20(int x, const char* abbr) {
  const uint16_t* lg = nhlLogoForDisplay(abbr);   // remix / alternatif : seulement en 28x28, reduit a 20
  if (lg != nhlLogoByAbbrev(abbr)) { drawLogoNHLArea(x, NFL_LOGO_Y, lg, NHL_LOGO_W, NFL_LOGO_W); return; }
  const uint16_t* n20 = nhlLogo20ByAbbrev(abbr);
  if (n20) drawLogoNHLScaled(x, NFL_LOGO_Y, n20, NHL_LOGO20_W, NFL_LOGO_W);   // identite (20->20), pas de perte
  else     drawLogoNHLScaled(x, NFL_LOGO_Y, nhlLogoByAbbrev(abbr), NHL_LOGO_W, NFL_LOGO_W);  // repli si jamais absent
}

// Labels de periode COURTS pour le format compact (entre les 2 logos, peu de
// place) - distincts de nhlPeriodLabel() (panneau 128px, plus d'espace,
// "1re"/"1st" etc.) : juste le chiffre, "P"/"OT" pour la prolongation,
// "TB"/"SO" pour les tirs de barrage.
const char* nhlPeriodLabelCompact(uint8_t period) {
  switch (period) {
    case 1: return "1";
    case 2: return "2";
    case 3: return "3";
    case 4: return T("P", "OT");
    case 5: return T("TB", "SO");
    default: return "-";
  }
}

// ====================== INDICATEURS : AVANTAGE NUMERIQUE (LNH) / POSSESSION (NFL) ======================
// Avantage numerique du match g : 0 = aucun/inconnu, 1 = visiteur en AN, 2 = local en AN.
// L'info vient du play-by-play (fetchNhlSituation) ; masquee si perimee, en entracte ou hors direct.
static int nhlPPFor(const GameNHL& g) {
  if (g.state != 1 || g.intermission || g.id == 0) return 0;
  for (int i = 0; i < nhlSitCount; i++)
    if (nhlSit[i].id == g.id) return (millis() - nhlSit[i].ms < SIT_FRESH_MS) ? nhlSit[i].pp : 0;
  return 0;
}

// Fleche pleine (4 px de large, 7 de haut) ; dir > 0 pointe a droite, sinon a gauche.
static void drawBadgeArrow(int x, int y, int dir, uint16_t col) {
  for (int i = 0; i < 4; i++)
    dma->drawFastVLine(dir > 0 ? x + i : x + 3 - i, y + i, 7 - 2 * i, col);
}

// Badge AN/PP du format 64 px : entre les deux logos, sous la periode. La fleche pointe vers l'equipe en avantage.
static void drawPPBadgeCompact(int px, int side) {
  uint16_t col = C(255, 210, 0);
  const char* t = T("AN", "PP");
  dma->setTextSize(1);
  dma->setTextColor(col);
  if (side == 1) { drawBadgeArrow(px + 21, 24, -1, col); dma->setCursor(px + 27, 24); }
  else           { dma->setCursor(px + 25, 24); drawBadgeArrow(px + 40, 24, +1, col); }
  dma->print(t);
}

// Badge AN/PP du format 128 px : petite police 3x5 sous le pointage de l'equipe en avantage
// (le centre est occupe par la periode et le chrono).
static void drawPPBadgeWide(int px, int side) {
  uint16_t col = C(255, 210, 0);
  const char* t = T("AN", "PP");
  dma->setFont(&TomThumb);
  dma->setTextSize(1);
  dma->setTextColor(col);
  if (side == 1) { drawBadgeArrow(px + 33, 24, -1, col); dma->setCursor(px + 39, 29); }
  else           { dma->setCursor(px + 82, 29); drawBadgeArrow(px + 91, 24, +1, col); }
  dma->print(t);
  dma->setFont();   // retour a la police normale (obligatoire)
}

// Ballon de football (8x5) + fleche vers l'equipe qui a la possession, dans la colonne centrale (y 13-17).
static void drawPossessionNFL(int px, int side) {
  uint16_t brown = C(190, 100, 30), lace = C(255, 255, 255), col = C(255, 210, 0);
  int bx = (side == 1) ? px + 26 : px + 30;
  static const uint8_t rowL[5] = {1, 0, 0, 0, 1};     // debut de chaque rangee
  static const uint8_t rowN[5] = {6, 8, 8, 8, 6};     // largeur de chaque rangee
  for (int r = 0; r < 5; r++) dma->drawFastHLine(bx + rowL[r], 13 + r, rowN[r], brown);
  dma->drawFastHLine(bx + 2, 15, 4, lace);            // lacets
  if (side == 1) drawBadgeArrow(px + 21, 12, -1, col);
  else           drawBadgeArrow(px + 40, 12, +1, col);
}

// ====================== ANIMATION PLEIN ECRAN : BUT (LNH) / TOUCHE (NFL) ======================
// Quand le favori marque, animation sur TOUT l'ecran (W px), police Roboto Condensed Bold (anim_polices.h).
//  LNH (14 s) : modele du CH aux couleurs de chaque equipe - 2 cycles de 5 s (BUT puis GOAL ; GOAL deux fois
//    en anglais) : rangees de mots qui defilent, bande qui s'ouvre, logo qui grossit, scintillement, gros mot
//    lettre par lettre, mot geant entre deux logos ; puis 4 s de fin : marqueur | logo | pointage.
//  NFL (16 s) : 2 cycles de 6 s - mot TOUCHE/TOUCHDOWN qui clignote puis reflet, eclatement en tranches
//    pendant que le logo grossit, surnom de l'equipe en contour avec le logo au centre ; puis 4 s de fin :
//    logos, marqueur, pointage. Un placement reprend la meme animation avec PLACEMENT / FIELD GOAL.
// Chaque image est composee dans un tampon RGB565 (W x H) puis envoyee une seule fois -> aucun scintillement.
#define ANIM_NHL_MS 14000UL
#define ANIM_NFL_MS 16000UL

struct AnimState {
  bool active;
  unsigned long t0, lastFrame, dur;
  uint16_t frames;                // images dessinees (diagnostic, voir le log de fin)
  uint8_t sport;
  uint16_t* fb;                   // image en cours (RGB565)
  const uint16_t* logo; int ln;   // logo RGB565 (0 = transparent), ln x ln px
  uint16_t bg, acc, echo, cMain[3], cBig[3], txt[2];   // LNH
  uint16_t p, s;                  // NFL
  char words[2][12];              // LNH : BUT / GOAL ; NFL : words[0] = mot, words[1] = surnom
  char who[28], score[32];
  AMask row[2], word, nick;       // masques fixes (rangees LNH, mot et surnom NFL)
  int8_t slice[16];               // NFL : decalage de chaque tranche de 2 lignes
};
AnimState anim = {};
static const uint16_t A_WHITE = 0xFFFF;

static uint16_t a565(uint32_t rgb) {
  return ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
}
static int aLuma(uint32_t c) { return (((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000; }

// Texte -> majuscules ASCII de la police (UTF-8 : accents retires, E accent aigu -> '^' qui porte le glyphe).
static void aAscii(const char* in, char* out, int cap) {
  int n = 0;
  for (const uint8_t* s = (const uint8_t*)in; *s && n < cap - 1; s++) {
    uint8_t c = *s;
    if (c == 0xC3 && s[1]) {
      uint8_t d = *++s & 0xDF;                     // 2e octet, minuscule -> majuscule (Latin-1 U+00C0..U+00FF)
      char r = '?';
      if (d == 0x89) r = '^';
      else if (d >= 0x80 && d <= 0x86) r = 'A'; else if (d == 0x87) r = 'C';
      else if (d >= 0x88 && d <= 0x8B) r = 'E'; else if (d >= 0x8C && d <= 0x8F) r = 'I';
      else if (d == 0x91) r = 'N'; else if (d >= 0x92 && d <= 0x96) r = 'O';
      else if (d >= 0x99 && d <= 0x9C) r = 'U'; else if (d == 0x9D || d == 0x9F) r = 'Y';
      out[n++] = r;
    } else if (c >= 0x80) {
      while ((s[1] & 0xC0) == 0x80) s++;           // autre caractere multi-octets : ignore
    } else {
      if (c >= 'a' && c <= 'z') c -= 32;
      if (c >= 0x20 && c <= 0x5E) out[n++] = c;
    }
  }
  out[n] = 0;
}

// Masque du texte s (n premiers caracteres, -1 = tous) ; le cadre est celui du texte complet + marge pad,
// pour que les lettres revelees une a une restent a la meme place.
static AMask aText(const GFXfont* f, const char* s, int n, int pad) {
  int cx = 0, x0 = 9999, x1 = -9999, y0 = 9999, y1 = -9999;
  for (const char* q = s; *q; q++) {
    const GFXglyph& g = f->glyph[(uint8_t)*q - f->first];
    if (g.width) {
      x0 = min(x0, cx + g.xOffset); x1 = max(x1, cx + g.xOffset + g.width);
      y0 = min(y0, (int)g.yOffset); y1 = max(y1, g.yOffset + g.height);
    }
    cx += g.xAdvance;
  }
  AMask m = {0, 0, nullptr};
  if (x1 <= x0) return m;
  m.w = x1 - x0 + 2 * pad; m.h = y1 - y0 + 2 * pad;
  m.p = (uint8_t*)calloc(m.w * m.h, 1);
  if (!m.p) { m.w = m.h = 0; return m; }
  cx = 0;
  int k = 0;
  for (const char* q = s; *q && (n < 0 || k < n); q++, k++) {
    const GFXglyph& g = f->glyph[(uint8_t)*q - f->first];
    uint32_t bit = g.bitmapOffset * 8;
    for (int y = 0; y < g.height; y++)
      for (int x = 0; x < g.width; x++, bit++)
        if (f->bitmap[bit >> 3] & (0x80 >> (bit & 7)))
          m.p[(g.yOffset - y0 + pad + y) * m.w + cx + g.xOffset - x0 + pad + x] = 1;
    cx += g.xAdvance;
  }
  return m;
}
static void aFree(AMask& m) { free(m.p); m.p = nullptr; m.w = m.h = 0; }

static inline bool aGet(const AMask& m, int x, int y) {
  return x >= 0 && y >= 0 && x < m.w && y < m.h && m.p[y * m.w + x];
}
// Pixel de la forme : 0 = lettre, 1 = lettre + 1 px, 2 = lettre + 2 px, 3 = bord interieur (lettre creuse),
// 4 = contour (lettre + 1 px, interieur retire).
static bool aShape(const AMask& m, int x, int y, int mode) {
  if (mode == 0) return aGet(m, x, y);
  if (mode == 1 || mode == 2) {
    int r = mode;
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (aGet(m, x + dx, y + dy)) return true;
    return false;
  }
  bool in = true;                                  // erosion 3x3
  for (int dy = -1; dy <= 1 && in; dy++) for (int dx = -1; dx <= 1; dx++) if (!aGet(m, x + dx, y + dy)) { in = false; break; }
  if (in) return false;
  return mode == 3 ? aGet(m, x, y) : aShape(m, x, y, 1);
}
// Peint la forme du masque a (x, y) ; colonnes >= cols et lignes hors [r0, r1) ignorees.
static void aPaint(const AMask& m, int x, int y, uint16_t c, int mode, int cols, int r0, int r1) {
  int g = (mode == 1 || mode == 4) ? 1 : (mode == 2 ? 2 : 0);
  for (int my = max(-g, r0); my < min(m.h + g, r1); my++) {
    int py = y + my;
    if (py < 0 || py >= H) continue;
    for (int mx = -g; mx < min(m.w + g, cols); mx++) {
      int px = x + mx;
      if (px < 0 || px >= W) continue;
      if (aShape(m, mx, my, mode)) anim.fb[py * W + px] = c;
    }
  }
}
// Lettre doublee : centre c[0], 1er contour c[1], 2e contour c[2] (1 px chacun).
static void aStamp(const AMask& m, int x, int y, const uint16_t* c) {
  aPaint(m, x, y, c[2], 2, 9999, -99, 9999); aPaint(m, x, y, c[1], 1, 9999, -99, 9999); aPaint(m, x, y, c[0], 0, 9999, -99, 9999);
}
// Boite des pixels allumes du masque (pour centrer sans la marge).
static void aBox(const AMask& m, int& bx, int& by, int& bw, int& bh) {
  int x0 = m.w, x1 = -1, y0 = m.h, y1 = -1;
  for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++)
    if (m.p[y * m.w + x]) { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); }
  if (x1 < 0) { bx = by = bw = bh = 0; return; }
  bx = x0; by = y0; bw = x1 - x0 + 1; bh = y1 - y0 + 1;
}
static int aTextW(const GFXfont* f, const char* s) { AMask m = aText(f, s, -1, 0); int w = m.w; aFree(m); return w; }
// Texte centre en (cx, cy), police 11 px (8 px s'il depasse maxw), avec contour optionnel.
static void aTextCenter(const char* s, int cx, int cy, int maxw, uint16_t c, int ring) {
  const GFXfont* f = aTextW(&RCB11, s) <= maxw ? &RCB11 : &RCB8;
  AMask m = aText(f, s, -1, 2);
  if (!m.p) return;
  int bx, by, bw, bh; aBox(m, bx, by, bw, bh);
  int x = cx - bw / 2 - bx, y = cy - bh / 2 - by;
  if (ring >= 0) aPaint(m, x, y, (uint16_t)ring, 1, 9999, -99, 9999);
  aPaint(m, x, y, c, 0, 9999, -99, 9999);
  aFree(m);
}
static void aFill(uint16_t c) { for (int i = 0; i < W * H; i++) anim.fb[i] = c; }
static void aCols(int x0, int x1, uint16_t c) {
  x0 = max(0, x0); x1 = min(W, x1);
  for (int y = 0; y < H; y++) for (int x = x0; x < x1; x++) anim.fb[y * W + x] = c;
}
// Logo agrandi/reduit (plus proche voisin) a size px, centre en (cx, cy).
static void aLogo(int size, int cx, int cy) {
  if (!anim.logo || size < 2) return;
  int x0 = cx - size / 2, y0 = cy - size / 2;
  for (int y = 0; y < size; y++) {
    int py = y0 + y; if (py < 0 || py >= H) continue;
    const uint16_t* row = anim.logo + (y * anim.ln / size) * anim.ln;
    for (int x = 0; x < size; x++) {
      int px = x0 + x; if (px < 0 || px >= W) continue;
      uint16_t v = row[x * anim.ln / size];
      if (v) anim.fb[py * W + px] = v;
    }
  }
}

// ---------------------------------------------------------------- LNH
static void nhlBand(float k, int logo) {
  k = k < 0 ? 0 : (k > 1 ? 1 : k);
  int hw = 3 + (int)(k * (W / 2));
  aCols(W / 2 - hw, W / 2 + hw, anim.bg);
  aLogo(logo, W / 2, H / 2);
  for (int side = -1; side <= 1; side += 2) {
    int x = W / 2 + side * hw;
    const int a[3] = {0, 1, 5}, b[3] = {1, 5, 6};
    const uint16_t c[3] = {A_WHITE, anim.acc, A_WHITE};
    for (int i = 0; i < 3; i++) {
      if (side > 0) aCols(x + a[i], x + b[i], c[i]); else aCols(x - b[i], x - a[i], c[i]);
    }
  }
}
static void nhlRow(int wi, int y, bool outline) {
  const AMask& m = anim.row[wi];
  if (!m.p) return;
  int gap = 20, x0 = (W - (3 * m.w + 2 * gap)) / 2;
  for (int i = 0; i < 3; i++) {
    int x = x0 + i * (m.w + gap);
    if (outline) aPaint(m, x, y, anim.echo, 3, 9999, -99, 9999); else aStamp(m, x, y, anim.cMain);
  }
}
static void nhlWord(int wi, const GFXfont* f, int n, const uint16_t* cols) {
  char s[14]; snprintf(s, sizeof(s), "%s!", anim.words[wi]);
  AMask m = aText(f, s, n, 3);
  if (m.p) { aStamp(m, (W - m.w) / 2, (H - m.h) / 2, cols); aFree(m); }
}
static void nhlHalf(float t, int wi) {
  int nAll = strlen(anim.words[wi]) + 1;
  if (t < 0.3f) { aFill(0); return; }
  if (t < 1.5f) {
    int d = (int)((t - 0.3f) * 3);
    nhlRow(wi, -13 + d, true);
    if (t >= 0.5f) nhlRow(wi, 19 + d, true);
    nhlRow(wi, 4, false);
    if (t >= 1.2f) nhlBand((t - 1.2f) / 0.3f, 28);
    return;
  }
  if (t < 2.35f) { aLogo(28 + (int)((t - 1.5f) * 10), W / 2, H / 2); return; }
  if (t < 2.55f) {                                         // scintillement : barres de couleurs claires
    aLogo(36, W / 2, H / 2);
    uint32_t r = (uint32_t)(t * 100) * 2654435761u;
    static const uint16_t gl[4] = {0xFFFF, 0xFFF4, 0xA7FF, 0xFE5F};
    for (int i = 0; i < 14; i++) {
      r = r * 1103515245u + 12345u; int x = W / 2 - 40 + (int)((r >> 8) % 80);
      r = r * 1103515245u + 12345u; int w = 1 + (int)((r >> 8) % 4);
      r = r * 1103515245u + 12345u; aCols(x, x + w, gl[(r >> 8) & 3]);
    }
    return;
  }
  if (t < 3.5f) {
    int n = min(nAll, (int)((t - 2.55f) / min(0.13f, 0.85f / nAll)) + 1);   // mot long (VICTOIRE) : lettres plus rapides
    if (n >= nAll && ((int)(t * 10)) % 3 == 0) n = nAll - 1;   // le '!' clignote
    nhlWord(wi, &RCB18, n, anim.cBig);
    return;
  }
  if (t < 3.7f) { aFill(0); return; }
  if (t < 4.1f) return;
  int n = min(nAll, (int)((t - 4.1f) / min(0.12f, 0.75f / nAll)) + 1);
  nhlWord(wi, &RCB22, n, anim.cMain);
  if (t >= 4.35f) {
    float k = min(1.0f, (t - 4.35f) / 0.25f);
    aLogo((int)(24 * k), W / 8, H / 2);
    aLogo((int)(24 * k), W * 7 / 8, H / 2);
  }
}
static void nhlFrame(float t) {
  aFill(anim.bg);
  if (t < 10.0f) { int wi = t < 5.0f ? 0 : 1; nhlHalf(t - wi * 5.0f, wi); return; }
  float tt = t - 10.0f;
  if (tt < 0.4f) { nhlRow(0, 4, false); nhlBand(tt / 0.4f, 28); return; }
  aLogo(28, W / 2, H / 2);
  int zone = W / 2 - 18;
  if (tt >= 0.4f)  aTextCenter(anim.who, zone / 2 + 2, H / 2, zone - 6, anim.txt[0], anim.txt[1]);
  if (tt >= 0.52f) aTextCenter(anim.score, W - zone / 2 - 2, H / 2, zone - 6, anim.txt[0], anim.txt[1]);
}

// ---------------------------------------------------------------- NFL
static void nflFrame(float t) {
  aFill(0);
  if (t >= 12.0f) {                                         // fin : logos, marqueur, pointage
    aLogo(26, 16, H / 2); aLogo(26, W - 16, H / 2);
    aTextCenter(anim.who, W / 2, 8, W - 66, anim.s, -1);
    AMask m = aText(&RCB8, anim.score, -1, 2);
    if (m.p) { int bx, by, bw, bh; aBox(m, bx, by, bw, bh); aPaint(m, W / 2 - bw / 2 - bx, 24 - bh / 2 - by, A_WHITE, 0, 9999, -99, 9999); aFree(m); }
    return;
  }
  float c = fmodf(t, 6.0f);
  const AMask& m = anim.word;
  if (!m.p) return;
  int wx = (W - m.w) / 2, wy = (H - m.h) / 2;
  if (c < 0.6f) { aPaint(m, wx, wy, ((int)(c * 10)) % 2 == 0 ? A_WHITE : anim.p, 0, 9999, -99, 9999); return; }
  if (c < 2.2f) {                                           // reflet blanc en diagonale
    aPaint(m, wx, wy, anim.p, 0, 9999, -99, 9999);
    int sx = (int)((c - 0.6f) / 1.6f * (W + 40)) - 20;
    for (int yy = 0; yy < m.h; yy++) {
      int py = wy + yy; if (py < 0 || py >= H) continue;
      int cx = sx + (m.h - yy) / 2;
      for (int px = cx - 2; px <= cx + 2; px++)
        if (px >= 0 && px < W && aGet(m, px - wx, yy)) anim.fb[py * W + px] = A_WHITE;
    }
    return;
  }
  if (c < 3.3f) {                                           // eclatement en tranches + logo qui grossit
    float k = (c - 2.2f) / 1.1f;
    for (int i = 0; i < H / 2 && i < 16; i++) {
      int y = i * 2;
      aPaint(m, wx + (int)(anim.slice[i] * k * 2), wy, anim.p, 0, 9999, y - wy, y - wy + 2);
    }
    aLogo(10 + (int)(12 * min(1.0f, k * 1.4f)), W / 2, H / 2);
    return;
  }
  const AMask& n = anim.nick;                               // surnom en contour, logo au centre
  if (n.p) {
    int show = min((int)n.w, (int)(n.w * (c - 3.3f) / 0.7f));
    aPaint(n, (W - n.w) / 2, (H - n.h) / 2, anim.s, 4, show, -99, 9999);
  }
  aLogo(26, W / 2, H / 2);
  if (c > 6.0f - 0.15f) aFill(0);
}

// ---------------------------------------------------------------- demarrage / boucle
static void animFreeAll() {
  aFree(anim.row[0]); aFree(anim.row[1]); aFree(anim.word); aFree(anim.nick);
  free(anim.fb); anim.fb = nullptr;
}

static void animStart() {
  const char* ab = goalReq.abbr;
  animFreeAll();
  anim.fb = (uint16_t*)malloc(W * H * 2);
  if (!anim.fb) { logAdd("Animation : plus de RAM"); return; }   // on saute l'animation
  bool win = goalReq.kind == 2;                 // victoire : sequence du but LNH, ligue = goalReq.sport (0..7)
  anim.sport = win ? 0 : goalReq.sport;
  aAscii(goalReq.who, anim.who, sizeof(anim.who));
  aAscii(goalReq.score, anim.score, sizeof(anim.score));
  if (anim.sport == 0) {
    uint32_t bg, acc = 0;
    if (win) { anim.logo = winLogo(goalReq.sport, ab, anim.ln); bg = winRGB(goalReq.sport, ab); }
    else { anim.logo = nhlLogoForDisplay(ab); anim.ln = NHL_LOGO_W; bg = nhlTeamRGB(ab); }
    bool found = false;
    if (!win || goalReq.sport == 0)
      for (auto& e : ANIM_NHL_COL) if (strcmp(e.a, ab) == 0) { bg = e.bg; acc = e.acc; found = true; }
    if (!found) acc = ((bg >> 16 & 255) * 35 / 100) << 16 | ((bg >> 8 & 255) * 35 / 100) << 8 | ((bg & 255) * 35 / 100);
    uint32_t e = 0;
    for (int sh = 0; sh <= 16; sh += 8) e |= (uint32_t)min(255, (int)((bg >> sh) & 255) + 50) << sh;
    anim.bg = a565(bg); anim.acc = a565(acc); anim.echo = a565(e);
    bool light = aLuma(bg) > 140;
    uint16_t A = anim.acc, Wt = A_WHITE;
    uint16_t cm[3] = {light ? A : Wt, light ? Wt : A, light ? A : Wt};
    uint16_t cb[3] = {light ? Wt : A, light ? A : Wt, light ? Wt : A};
    memcpy(anim.cMain, cm, sizeof(cm)); memcpy(anim.cBig, cb, sizeof(cb));
    anim.txt[0] = light ? A : Wt; anim.txt[1] = light ? Wt : A;
    if (win) { strcpy(anim.words[0], cfgLang == 0 ? "VICTOIRE" : "VICTORY"); strcpy(anim.words[1], "WIN"); }
    else { strcpy(anim.words[0], cfgLang == 0 ? "BUT" : "GOAL"); strcpy(anim.words[1], "GOAL"); }
    for (int i = 0; i < 2; i++) { char s[14]; snprintf(s, sizeof(s), "%s!", anim.words[i]); anim.row[i] = aText(&RCB13, s, -1, 3); }
    if (!anim.who[0]) snprintf(anim.who, sizeof(anim.who), "%s!", anim.words[0]);
    anim.dur = ANIM_NHL_MS;
  } else {
    anim.logo = nflLogoByAbbrev(ab); anim.ln = NFL_LOGO_W;
    uint32_t p = nflTeamRGB(ab), s = 0xFFFFFF; const char* nick = ab;
    for (auto& e : ANIM_NFL_COL) if (strcmp(e.a, ab) == 0) { p = e.p; s = e.s; nick = e.nick; }
    anim.p = a565(p); anim.s = a565(s);
    const char* w = goalReq.kind == 0 ? (cfgLang == 0 ? "TOUCH^" : "TOUCHDOWN") : (cfgLang == 0 ? "PLACEMENT" : "FIELD GOAL");
    anim.word = aText(aTextW(&RCB22, w) <= W - 16 ? &RCB22 : &RCB18, w, -1, 0);
    int bx, by, bw, bh; aBox(anim.word, bx, by, bw, bh);     // cadre = lettres seulement (comme crop())
    if (anim.word.p && (bx || by || bw != anim.word.w)) {
      AMask c = {(int16_t)bw, (int16_t)bh, (uint8_t*)calloc(bw * bh, 1)};
      if (c.p) for (int y = 0; y < bh; y++) memcpy(c.p + y * bw, anim.word.p + (y + by) * anim.word.w + bx, bw);
      aFree(anim.word); anim.word = c;
    }
    anim.nick = aText(aTextW(&RCB22, nick) <= W - 20 ? &RCB22 : &RCB18, nick, -1, 2);
    uint32_t r = 0;
    for (const char* q = ab; *q; q++) r = r * 31 + *q;
    for (int i = 0; i < 16; i++) {
      r = r * 1103515245u + 12345u; int v = 3 + (int)((r >> 8) % 18);
      r = r * 1103515245u + 12345u; anim.slice[i] = ((r >> 8) & 1) ? v : -v;
    }
    if (!anim.who[0]) strncpy(anim.who, nick, sizeof(anim.who) - 1);
    anim.dur = ANIM_NFL_MS;
  }
  anim.t0 = millis(); anim.lastFrame = 0; anim.frames = 0; anim.active = true;
  logAdd(String("Animation ") + (win ? "victoire " : anim.sport == 0 ? "but " : "touche ") + ab + " : debut (" + anim.who + ")");
}

static void animDrawFrame(unsigned long el) {
  float t = el / 1000.0f;
  if (anim.sport == 0) nhlFrame(t); else nflFrame(t);
  // Ordre de balayage des panneaux 1/16 : les lignes y et y+16 s'allument ensemble, on envoie donc
  // chaque paire (y, y+16) a la suite pour que les deux moities de l'ecran changent en meme temps.
  for (int yi = 0; yi < H; yi++) {
    int y = (yi >> 1) + ((yi & 1) ? H / 2 : 0);
    const uint16_t* row = anim.fb + y * W;
    for (int x = 0; x < W; x++) dma->drawPixel(x, y, row[x]);
  }
}

// Appelee a chaque tour de loop(). Renvoie true tant que l'animation occupe l'ecran (loop() ne dessine rien d'autre).
static bool animTick(unsigned long now) {
  if (!anim.active && goalReq.pending) {
    goalReq.pending = false;
    bool on = goalReq.kind == 2 ? cfgWinAnim : goalReq.sport == 0 ? cfgGoalAnimNHL : cfgGoalAnimNFL;
    if (on && screenOn()) { animStart(); now = millis(); }   // 'now' date d'avant animStart : sinon now - t0 deborde et l'animation s'arrete aussitot
    else logAdd(String("Animation ignoree : ") + (!on ? "desactivee" : "ecran eteint"));
  }
  if (!anim.active) return false;
  unsigned long el = now - anim.t0;
  if (el >= anim.dur) {
    logAdd("Animation : fin (" + String(anim.frames) + " images en " + String(el) + " ms)");
    anim.active = false;
    animFreeAll();
    dirty = true;                               // retour a l'affichage normal (nouveau score compris)
    return false;
  }
  if (now - anim.lastFrame >= 40) { anim.lastFrame = now; animDrawFrame(el); dma->show(); anim.frames++; }
  return true;
}

void drawPanelNHLCompact(int px, const GameNHL& g) {
  // Meme mise en page que le MLB/NFL : logos 20x20 flush aux bords,
  // heure/statut en bas. Voir drawNhlTeam20() pour la source des logos.
  drawNhlTeam20(px,                   g.awayAbbr);
  drawNhlTeam20(px + NFL_COL_RIGHT_X, g.homeAbbr);

  if (g.state == 1) {     // EN DIRECT (format condense : pas le favori, ou aucun favori) : score + periode
    drawScoreNFL(px, g.awayScore);
    drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
    drawQuarterNFL(px, nhlPeriodLabelCompact(g.period));   // entre les 2 logos, comme le quart NFL - pas au niveau du pointage
    { int pp = nhlPPFor(g); if (pp) drawPPBadgeCompact(px, pp); }   // AN/PP + fleche vers l'equipe en avantage
  } else if (g.state == 2) {     // termine
    drawScoreNFL(px, g.awayScore);
    drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
    const char* txt = g.wasSO ? T("F/TB", "F/SO")
                     : g.wasOT ? T("F/P", "F/OT")
                     : T("Fin", "Final");
    drawClockNFL(px, txt, C(120, 120, 120));
  } else {                 // programme, pas encore commence
    drawClockNFL(px, g.timeStr, C(120, 120, 120));
  }
}

// ====================== NHL : UN MATCH SUR 128px (2 panneaux fusionnes) ======================
void drawPanelNHL(int px, const GameNHL& g) {
  drawLogoNHL(px + 2, 2, nhlLogoForDisplay(g.awayAbbr));
  drawLogoNHL(px + 128 - NHL_LOGO_W - 2, 2, nhlLogoForDisplay(g.homeAbbr));

  if (g.state == 1) {
    drawScoreNHL(px + 2 + NHL_LOGO_W + 4, g.awayScore, false);
    drawScoreNHL(px + 128 - NHL_LOGO_W - 2 - 4, g.homeScore, true);
    drawCenterLiveNHL(px, g);
    { int pp = nhlPPFor(g); if (pp) drawPPBadgeWide(px, pp); }       // AN/PP + fleche vers l'equipe en avantage
  } else if (g.state == 2) {
    drawScoreNHL(px + 2 + NHL_LOGO_W + 4, g.awayScore, false);
    drawScoreNHL(px + 128 - NHL_LOGO_W - 2 - 4, g.homeScore, true);
    const char* txt = g.wasSO ? T("F/TB", "F/SO")
                     : g.wasOT ? T("F/P", "F/OT")
                     : T("Fin", "Final");
    drawCenterTextNHL(px, txt, C(120, 120, 120));
  } else {
    drawCenterTextNHL(px, g.timeStr, C(120, 120, 120));
  }
}

// Repli generique 64px "rien a montrer ici" - contrairement a drawNoGame()
// (MLB), ne suppose PAS quel sport est actif, donc n'affiche aucun logo
// d'equipe (utilise dans les contextes multi-sport / NHL pour eviter
// d'afficher un logo MLB sur un panneau NHL).
void drawEmptySlot(int px, const char* txt) {
  uint16_t col = C(90, 90, 90);
  dma->setTextSize(1);
  dma->setTextColor(col);
  int w = strlen(txt) * 6;
  dma->setCursor(px + 32 - w / 2, 12);
  dma->print(txt);
}


// Aucun match NHL a montrer sur ce slot 128px.
// Downscale nearest-neighbor generique d'un logo NHL carre (28x28 equipe ou
// 20x20 bouclier) vers une taille plus petite - utilise pour faire tenir le
// placeholder "aucun match" sur UN SEUL panneau 64px, comme le MLB.
void drawLogoNHLScaled(int xo, int yo, const uint16_t* src, int srcSize, int dstSize) {
  if (!src) { dma->drawRect(xo, yo, dstSize, dstSize, C(40, 40, 40)); return; }
  for (int y = 0; y < dstSize; y++) {
    int sy = (y * srcSize) / dstSize;
    for (int x = 0; x < dstSize; x++) {
      int sx = (x * srcSize) / dstSize;
      dma->drawPixel(xo + x, yo + y, src[sy * srcSize + sx]);
    }
  }
}

// NHL "aucun match" - tient maintenant sur UN SEUL panneau 64px (logo a
// gauche 28x28, texte majuscule sur 2 lignes a cote), exactement comme le
// MLB - les panneaux economises servent au classement (voir renderUnified).
// ====================== NFL : RENDU SUR UN PANNEAU 64px ======================
// Disposition : logo 20x20 de chaque cote, quart entre les deux logos,
// chrono entre les deux pointages, un pointage sous chaque logo.
// (NFL_COL_RIGHT_X / NFL_LOGO_Y / NFL_BOT_Y sont definis plus haut, juste
// apres les includes - voir le commentaire la-bas.)

void drawTeamLogoNFL(int xo, int yo, const uint16_t* logo) {
  if (!logo) { dma->drawRect(xo, yo, NFL_LOGO_W, NFL_LOGO_H, C(40, 40, 40)); return; }
  for (int y = 0; y < NFL_LOGO_H; y++)
    for (int x = 0; x < NFL_LOGO_W; x++)
      dma->drawPixel(xo + x, yo + y, logo[y * NFL_LOGO_W + x]);
}

// Pointage centre sous son logo (colonne de 20px). colLeft est ABSOLU.
void drawScoreNFL(int colLeft, int score) {
  if (score < 0) return;
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", score);
  int w = strlen(buf) * 6;
  dma->setTextSize(1);
  dma->setTextColor(C(255, 255, 255));
  dma->setCursor(colLeft + (NFL_LOGO_W - w) / 2, NFL_BOT_Y);
  dma->print(buf);
}

// Quart, entre les deux logos (colonne centrale de 24px). MEME taille que
// le score et la temperature (textSize 1) pour une apparence uniforme sur
// tout le panneau, plutot que le quart en plus gros que le reste.
void drawQuarterNFL(int px, const char* lbl) {
  if (!lbl || !lbl[0]) return;
  int n = strlen(lbl);
  dma->setTextColor(C(239, 159, 39));
  dma->setTextSize(1);
  int w = n * 6;
  dma->setCursor(px + 32 - w / 2, 5); 
  dma->print(lbl);
}

// Chrono / "Fin" / heure de debut, entre les deux pointages.
void drawClockNFL(int px, const char* txt, uint16_t col) {
  if (!txt) return; // Sécurité de chaîne
  int w = strlen(txt) * 6;
  dma->setTextSize(1);
  dma->setTextColor(col);
  dma->setCursor(px + 32 - w / 2, NFL_BOT_Y);
  dma->print(txt);

  }


// Ligne de terrain (rangee du bas, y 31, libre sous les chiffres) : zones des buts rouges (4 LED),
// terrain vert, 2 LED eteintes au milieu, ballon jaune. ballYd : 0 = but du visiteur (gauche).
static void drawFieldLine(int px, int ballYd) {
  const uint16_t red = C(200, 25, 25), green = C(0, 130, 35);
  dma->drawFastHLine(px, 31, 4, red);
  dma->drawFastHLine(px + 4, 31, 27, green);
  dma->drawFastHLine(px + 33, 31, 27, green);
  dma->drawFastHLine(px + 60, 31, 4, red);
  int x = (ballYd < 50) ? 4 + ballYd * 27 / 50 : (ballYd == 50 ? 31 : 33 + (ballYd - 51) * 27 / 49);
  if (ballYd == 100) x = 59;
  dma->drawPixel(px + x, 31, C(255, 210, 0));
  if (ballYd == 50) dma->drawPixel(px + 32, 31, C(255, 210, 0));
}

// NFL / NBA / NCAA : meme structure (GameESPN) et meme mise en page -> un seul dessin.
// la / lh = logos 20x20 du visiteur et du local.
static void drawPanelESPN(int px, const GameESPN& g, const uint16_t* la, const uint16_t* lh) {
  const uint16_t grey = C(120, 120, 120);
  drawTeamLogoNFL(px,                   NFL_LOGO_Y, la);
  drawTeamLogoNFL(px + NFL_COL_RIGHT_X, NFL_LOGO_Y, lh);
  if (g.state == 0) { drawClockNFL(px, g.timeStr, grey); return; }   // pas encore commence : heure locale
  drawScoreNFL(px, g.awayScore);
  drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
  if (g.state == 2) {
    drawQuarterNFL(px, g.wasOT ? nbaPeriodLabel(g.period) : "");
    drawClockNFL(px, T("Fin", "Final"), grey);
  } else if (g.halftime) {
    drawClockNFL(px, T("Demi", "Half"), grey);
  } else {
    drawQuarterNFL(px, nbaPeriodLabel(g.period));                  // Q1-Q4, OT, 2OT
    if (g.poss) drawPossessionNFL(px, g.poss);     // ballon + fleche (NFL seulement : poss = 0 ailleurs)
    if (g.ballYd >= 0) drawFieldLine(px, g.ballYd); // NFL / NCAA en jeu
    // Entre deux jeux le chrono est fige : c'est normal, l'API renvoie le temps arrete.
    drawClockNFL(px, g.clockStr, grey);
  }
}

void drawPanelNFL(int px, const GameNFL& g) {
  drawPanelESPN(px, g, nflLogoByAbbrev(g.awayAbbr), nflLogoByAbbrev(g.homeAbbr));
}

// Aucun match NFL : logo du favori s'il y en a un, sinon juste le texte.
void drawNoGameNFL(int px) {
  // Logo 20x20 natif du favori, sinon le bouclier NFL : le panneau indique toujours de quel sport il s'agit.
  const uint16_t* lg = cfgFavTeamNFL[0] ? nflLogoByAbbrev(cfgFavTeamNFL) : LOGO_NFL_SHIELD;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  drawNoGameText(px);
}

void drawNoGameNHL(int px) {
  // Sans favori : bouclier NHL 28x28 natif. Sinon SON logo 28x28 (normal ou alternatif selon le choix de l'equipe).
  if (cfgFavTeamNHL[0] == 0) blit565(px + 1, 2, LOGO_NHL_SHIELD28, NHL_SHIELD28_W, NHL_SHIELD28_H);
  else                       drawLogoNHL(px + 1, 2, nhlLogoForDisplay(cfgFavTeamNHL));
  drawNoGameText(px);
}

// ====================== PWHL / NBA / NCAA : UN MATCH SUR 64x32 ======================
// Meme mise en page que la NFL (logos 20x20 aux deux bouts, periode entre les
// logos, pointage sous chaque logo, chrono / "Fin" / heure au centre) : on
// reutilise les helpers NFL (drawTeamLogoNFL, drawScoreNFL, drawQuarterNFL,
// drawClockNFL) - memes dimensions 20x20.

// PWHL : une equipe sans logo (nouvelle equipe, code inconnu) est affichee par
// son code en texte dans la meme zone 20x20 - jamais un trou noir.
void drawPwhlTeam20(int x, const char* abbr, int ahl) {   // ahl : 0 PWHL, 1 AHL, 2 LHJMQ
  const uint16_t* lg = ahl == 1 ? ahlLogo(abbr) : ahl == 2 ? lhjmqLogoByAbbrev(abbr) : pwhlLogoByAbbrev(abbr);
  if (lg) { drawTeamLogoNFL(x, NFL_LOGO_Y, lg); return; }
  dma->drawRect(x, NFL_LOGO_Y, NFL_LOGO_W, NFL_LOGO_H, C(60, 60, 60));
  int n = strlen(abbr);
  dma->setTextSize(1);
  dma->setTextColor(C(200, 200, 200));
  if (n * 6 <= NFL_LOGO_W) {
    dma->setCursor(x + (NFL_LOGO_W - n * 6) / 2 + 1, NFL_LOGO_Y + 6);
    dma->print(abbr);
  } else {   // 4+ caracteres : petite police
    dma->setFont(&TomThumb);
    int16_t bx, by; uint16_t bw, bh;
    dma->getTextBounds(abbr, 0, 13, &bx, &by, &bw, &bh);
    dma->setCursor(x + (NFL_LOGO_W - (int)bw) / 2, NFL_LOGO_Y + 13);
    dma->print(abbr);
    dma->setFont();
  }
}

void drawPanelHT(int px, const GamePWHL& g, int ahl) {
  drawPwhlTeam20(px,                   g.awayAbbr, ahl);
  drawPwhlTeam20(px + NFL_COL_RIGHT_X, g.homeAbbr, ahl);
  if (g.state == 1) {     // EN DIRECT : pointages + periode (pas de chrono dans cette API)
    drawScoreNFL(px, g.awayScore);
    drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
    drawQuarterNFL(px, nhlPeriodLabelCompact(g.period));
    if (g.intermission) drawClockNFL(px, T("Ent", "Int"), C(120, 120, 120));
  } else if (g.state == 2) {
    drawScoreNFL(px, g.awayScore);
    drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
    const char* txt = g.wasSO ? T("F/TB", "F/SO")
                     : g.wasOT ? T("F/P", "F/OT")
                     : T("Fin", "Final");
    drawClockNFL(px, txt, C(120, 120, 120));
  } else {
    drawClockNFL(px, g.timeStr, C(120, 120, 120));
  }
}

void drawPanelPWHL(int px, const GamePWHL& g) { drawPanelHT(px, g, false); }
void drawPanelAHL(int px, const GamePWHL& g)  { drawPanelHT(px, g, 1); }
void drawPanelLHJMQ(int px, const GamePWHL& g) { drawPanelHT(px, g, 2); }

// LHJMQ "aucun match" : logo du favori (20x20) ou, sans favori, celui de la ligue (38x28).
void drawNoGameLHJMQ(int px) {
  const uint16_t* lg = cfgFavTeamLHJMQ[0] ? lhjmqLogoByAbbrev(cfgFavTeamLHJMQ) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1, (PANEL_RES_Y - LHJMQ_LEAGUE_H) / 2, LOGO_LHJMQ_LEAGUE, LHJMQ_LEAGUE_W, LHJMQ_LEAGUE_H);
  drawNoGameText(px);
}

// AHL "aucun match" : logo du favori (20x20) ou, sans favori, celui de la ligue (28x28).
void drawNoGameAHL(int px) {
  const uint16_t* lg = cfgFavTeamAHL[0] ? ahlLogo(cfgFavTeamAHL) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1, (PANEL_RES_Y - AHL_LEAGUE_H) / 2, LOGO_AHL_LEAGUE, AHL_LEAGUE_W, AHL_LEAGUE_H);
  drawNoGameText(px);
}

// PWHL "aucun match" : logo du favori (20x20) ou, sans favori, l'emblem de la ligue.
void drawNoGamePWHL(int px) {
  const uint16_t* lg = cfgFavTeamPWHL[0] ? pwhlLogoByAbbrev(cfgFavTeamPWHL) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1, 7, LOGO_PWHL_LEAGUE, PWHL_LEAGUE_W, PWHL_LEAGUE_H);
  drawNoGameText(px);
}

// Periode NBA / NCAA : Q1-Q4, OT, 2OT...
const char* nbaPeriodLabel(uint8_t period) {
  static char buf[8];
  if (period >= 1 && period <= 4) { snprintf(buf, sizeof(buf), "Q%d", period); return buf; }
  if (period == 5) return "OT";
  if (period > 5)  { snprintf(buf, sizeof(buf), "%dOT", period - 4); return buf; }
  return "";
}

void drawPanelNBA(int px, const GameNBA& g) {
  drawPanelESPN(px, g, nbaLogoByAbbrev(g.awayAbbr), nbaLogoByAbbrev(g.homeAbbr));
}

// NBA "aucun match" : logo du favori (20x20) ou, sans favori, la silhouette de la ligue.
void drawNoGameNBA(int px) {
  const uint16_t* lg = cfgFavTeamNBA[0] ? nbaLogoByAbbrev(cfgFavTeamNBA) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1 + (28 - NBA_LEAGUE_W) / 2, 2, LOGO_NBA_LEAGUE, NBA_LEAGUE_W, NBA_LEAGUE_H);
  drawNoGameText(px);
}

// Logo manquant -> logo NCAA (le classement change, il peut manquer des logos).
static const uint16_t* ncaaLogo(const char* ab) {
  const uint16_t* l = ncaaLogoByAbbrev(ab);
  return l ? l : LOGO_NCAA_NCAA;
}

void drawPanelNCAA(int px, const GameNCAA& g) {
  drawPanelESPN(px, g, ncaaLogo(g.awayAbbr), ncaaLogo(g.homeAbbr));
}

// ====================== CFL ======================
// Meme mise en page que la NFL (GameESPN). Logo alternatif si l'equipe est cochee (cfgAltCFL) ;
// code inconnu -> cadre gris (drawTeamLogoNFL).
static const uint16_t* cflLogo(const char* ab) { return cflLogoByAbbrev(ab, altListHas(cfgAltCFL, ab)); }
void drawPanelCFL(int px, const GameCFL& g) {
  drawPanelESPN(px, g, cflLogo(g.awayAbbr), cflLogo(g.homeAbbr));
}
// CFL "aucun match" : logo du favori (20x20) ou, sans favori, le ballon de la ligue.
void drawNoGameCFL(int px) {
  const uint16_t* lg = cfgFavTeamCFL[0] ? cflLogo(cfgFavTeamCFL) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1 + (28 - CFL_LEAGUE_W) / 2, (32 - CFL_LEAGUE_H) / 2, LOGO_CFL_LEAGUE, CFL_LEAGUE_W, CFL_LEAGUE_H);
  drawNoGameText(px);
}

// ====================== PREMIER LEAGUE (EPL) ======================
// Meme mise en page que la NFL : logos 20x20 aux deux bouts (visiteur a gauche, local a droite),
// pointage sous chaque logo. En direct : la demie en haut (1re / 2e), la minute de jeu en bas
// ("67'", "90+3'") ; "Mi-t" a la mi-temps. Code inconnu (equipe promue) -> cadre gris.
static const uint16_t* eplLogo(const char* ab) { return eplLogoByAbbrev(ab); }
void drawPanelEPL(int px, const GameEPL& g) {
  const uint16_t grey = C(120, 120, 120);
  drawTeamLogoNFL(px,                   NFL_LOGO_Y, eplLogo(g.awayAbbr));
  drawTeamLogoNFL(px + NFL_COL_RIGHT_X, NFL_LOGO_Y, eplLogo(g.homeAbbr));
  if (g.state == 0) { drawClockNFL(px, g.timeStr, grey); return; }   // a venir : heure locale (ou "Rep.")
  drawScoreNFL(px, g.awayScore);
  drawScoreNFL(px + NFL_COL_RIGHT_X, g.homeScore);
  if (g.state == 2)    drawClockNFL(px, T("Fin", "Final"), grey);
  else if (g.halftime) drawClockNFL(px, T("Mi-t", "HT"), grey);
  else {
    drawQuarterNFL(px, g.period >= 2 ? T("2e", "2H") : T("1re", "1H"));
    drawClockNFL(px, g.clockStr, grey);
  }
}
// EPL "aucun match" : logo du favori (20x20) ou, sans favori, le lion de la ligue.
void drawNoGameEPL(int px) {
  const uint16_t* lg = cfgFavTeamEPL[0] ? eplLogo(cfgFavTeamEPL) : nullptr;
  if (lg) drawTeamLogoNFL(px + 5, 6, lg);
  else    blit565(px + 1 + (28 - EPL_LEAGUE_W) / 2, (32 - EPL_LEAGUE_H) / 2, LOGO_EPL_LEAGUE, EPL_LEAGUE_W, EPL_LEAGUE_H);
  drawNoGameText(px);
}
// Classement EPL : diapositive sl = rangs sl*4+1 a sl*4+4. Rangee de 8 px : rang (bleu = 4 premiers,
// places en Ligue des champions ; rouge = 3 derniers, relegation), abreviation a la couleur de l'equipe, points.
void drawStandingsEPL(int px, int sl) {
  int i0 = sl * EPL_STAND_PER;
  if (sl < 0 || i0 >= standCountEPL) return;
  dma->setTextSize(1);
  for (int k = 0; k < EPL_STAND_PER && i0 + k < standCountEPL; k++) {
    const StandTeamEPL& t = standEPL[i0 + k];
    int rank = i0 + k + 1, y = k * 8;
    char buf[6];
    snprintf(buf, sizeof(buf), "%d", rank);
    dma->setTextColor(rank <= 4 ? C(90, 170, 255) : rank > standCountEPL - 3 ? C(255, 70, 70) : C(160, 160, 160));
    dma->setCursor(px + 12 - (int)strlen(buf) * 6, y);
    dma->print(buf);
    uint32_t rgb = eplTeamRGB(t.abbr);
    dma->setTextColor(C((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    dma->setCursor(px + 18, y);
    dma->print(t.abbr);
    snprintf(buf, sizeof(buf), "%d", t.pts);
    dma->setTextColor(C(239, 159, 39));
    dma->setCursor(px + 64 - (int)strlen(buf) * 6, y);
    dma->print(buf);
  }
}

// Top 6 NCAA : 2 colonnes x 3 rangees. Chaque case (32x10) : rang, logo 10x10
// (reduit du 20x20), bilan en police 3x5.
void drawRankingNCAA(int px) {
  for (int i = 0; i < rankCountNCAA && i < 6; i++) {
    int cx = px + (i / 3) * 32;
    int y0 = 1 + (i % 3) * 10;
    char num[3];
    snprintf(num, sizeof(num), "%d", i + 1);
    dma->setFont(&TomThumb);
    dma->setTextSize(1);
    dma->setTextColor(C(255, 255, 255));
    dma->setCursor(cx, y0 + 8);
    dma->print(num);
    dma->setTextColor(C(160, 160, 160));
    dma->setCursor(cx + 16, y0 + 8);
    dma->print(rankNCAA[i].rec);
    dma->setFont();
    drawLogoNHLArea(cx + 5, y0, ncaaLogo(rankNCAA[i].abbr), 20, 10);
  }
}

// NCAA "aucun match" : logo de l'equipe favorite (favSlot 0-5) ou logo NCAA.
void drawNoGameNCAA(int px, int favSlot) {
  const bool hasFav = (favSlot >= 0 && favSlot < 7 && cfgFavNCAA[favSlot][0] != 0);
  drawTeamLogoNFL(px + 5, 6, hasFav ? ncaaLogo(cfgFavNCAA[favSlot]) : LOGO_NCAA_NCAA);
  drawNoGameText(px);
}

// ====================== PROCHAIN MATCH DU FAVORI (64x32) ======================
// Favori sans match aujourd'hui (4.2.0, comme le Pi 1.5.2) : son logo a gauche, a la place de "aucun match" ;
// a droite la date en blanc ("DEMAIN", sinon "SAM" / "5/12" sur 2 lignes ; anglais "SAT" / "12/5") et l'heure locale en gris.
// Police 5x7 du panneau ; TomThumb si le texte depasse la zone de 35 px. Accents dessines a la main :
// \x01 = E accent aigu, \x02 = U accent circonflexe.
#define FL_X0 29                       // zone texte : px+29 .. px+63
#define FL_W  35
static void flText(int px, const char* s, int y, uint16_t col) {
  int n = strlen(s), w = 6 * n - 1;
  dma->setTextColor(col);
  if (w <= FL_W) {
    int x = px + FL_X0 + (FL_W - w) / 2;
    dma->setFont(nullptr); dma->setTextSize(1);
    for (int i = 0; i < n; i++) {
      char c = s[i];
      dma->setCursor(x + 6 * i, y);
      dma->print(c == '\x01' ? 'E' : c == '\x02' ? 'U' : c);
      int ax = x + 6 * i;
      if (c == '\x01') { dma->drawPixel(ax + 2, y - 1, col); dma->drawPixel(ax + 3, y - 2, col); }
      if (c == '\x02') { dma->drawPixel(ax + 1, y - 1, col); dma->drawPixel(ax + 2, y - 2, col); dma->drawPixel(ax + 3, y - 1, col); }
    }
    return;
  }
  char t[16]; int k = 0;                                     // petite police : sans accents
  for (int i = 0; i < n && k < 15; i++) t[k++] = s[i] == '\x01' ? 'E' : s[i] == '\x02' ? 'U' : s[i];
  t[k] = 0;
  dma->setFont(&TomThumb);
  int16_t bx, by; uint16_t bw, bh;
  dma->getTextBounds(t, 0, 0, &bx, &by, &bw, &bh);
  dma->setCursor(px + FL_X0 + (FL_W - (int)bw) / 2 - bx, y + 6);
  dma->print(t);
  dma->setFont(nullptr);
}
// slot (NCAA) : favori a montrer ; -1 = les favoris a tour de role (une tuile par etape ou elle s'affiche).
void drawFavLater(int k, int px, int slot) {
  NextFav nf = nextFav[k];
  if (k == 4 && slot >= 0 && slot < 7) nf = nextNcaa[slot];
  else if (k == 4) {
    int L[7], n = ncaaLaterList(L);
    if (n) nf = nextNcaa[L[(combinedStandRot / 2) % n]];
  }
  const char* t = nf.team;
  switch (k) {                                               // meme logo et meme place que "aucun match"
    case 0: drawLogoNHL(px + 1, 2, nhlLogoForDisplay(t)); break;
    case 1: drawLogo(px + 7, 8, mlbLogoById(atoi(t))); break;
    case 2: drawTeamLogoNFL(px + 5, 6, nflLogoByAbbrev(t)); break;
    case 3: drawTeamLogoNFL(px + 5, 6, nbaLogoByAbbrev(t)); break;
    case 4: drawTeamLogoNFL(px + 5, 6, ncaaLogo(t)); break;
    case 5: { const uint16_t* lg = pwhlLogoByAbbrev(t); if (lg) drawTeamLogoNFL(px + 5, 6, lg); else drawPwhlTeam20(px + 5, t, false); } break;
    case 6: drawTeamLogoNFL(px + 5, 6, cflLogo(t)); break;
    case 7: drawTeamLogoNFL(px + 5, 6, eplLogo(t)); break;
    case 8: { const uint16_t* lg = ahlLogo(t); if (lg) drawTeamLogoNFL(px + 5, 6, lg); else drawPwhlTeam20(px + 5, t, true); } break;
    case 9: { const uint16_t* lg = lhjmqLogoByAbbrev(t); if (lg) drawTeamLogoNFL(px + 5, 6, lg); else drawPwhlTeam20(px + 5, t, 2); } break;
  }
  static const char* const JF[7] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
  static const char* const JE[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  time_t st = nf.start, now = time(nullptr);
  struct tm d, n; localtime_r(&st, &d); localtime_r(&now, &n);
  long dd = nflDaysFromCivil(d.tm_year + 1900, d.tm_mon + 1, d.tm_mday) - nflDaysFromCivil(n.tm_year + 1900, n.tm_mon + 1, n.tm_mday);
  char hm[6]; snprintf(hm, sizeof(hm), "%02d:%02d", d.tm_hour, d.tm_min);
  uint16_t white = C(255, 255, 255), grey = C(130, 130, 130);
  if (dd <= 1) {                                             // "DEMAIN" (ou "AUJ." s'il commence plus tard aujourd'hui)
    flText(px, dd <= 0 ? T("AUJ.", "TODAY") : T("DEMAIN", "TOMORROW"), 7, white);
    flText(px, hm, 18, grey);
  } else {
    char l2[12];
    if (cfgLang == 0) snprintf(l2, sizeof(l2), "%d/%d", d.tm_mday, d.tm_mon + 1);   // jour/mois (option B choisie par Julien)
    else              snprintf(l2, sizeof(l2), "%d/%d", d.tm_mon + 1, d.tm_mday);
    flText(px, cfgLang == 0 ? JF[d.tm_wday] : JE[d.tm_wday], 2, white);
    flText(px, l2, 12, white);
    flText(px, hm, 23, grey);
  }
}

// ====================== HORLOGE + METEO (panneau droit) ======================
void drawWeatherClock(int px) {
  // Ligne du haut : heure a GAUCHE, date a DROITE (ex: "16:45    08/07").
  // Les deux font 5 caracteres = 30px chacun ; sur un panneau de 64px il ne
  // reste que ~2px de marge de chaque cote, d'ou le collage aux bords.
  struct tm t;
  char hm[6] = "--:--";
  char dt[6] = "--/--";
  bool haveTime = getLocalTime(&t, 20);
  if (haveTime) {
    strftime(hm, sizeof(hm), "%H:%M", &t);
    strftime(dt, sizeof(dt), "%d/%m", &t);   // jour/mois (convention d'ici)
  }
  dma->setTextSize(1);
  dma->setTextColor(C(255, 255, 255));
  dma->setCursor(px + 1, 1);
  dma->print(hm);
  dma->setTextColor(C(170, 170, 170));       // date un peu plus discrete que l'heure
  dma->setCursor(px + 63 - (strlen(dt) * 6), 1);
  dma->print(dt);

  // Pictogramme (bas-gauche)
  int cat = wxValid ? wxCategory(wxCode, wxIsDay) : WX_CLOUD;
  drawWxIcon(px + 15, 21, cat);

  // Temperature (bas-droite)
  if (wxValid) {
    char tmp[6];
    snprintf(tmp, sizeof(tmp), "%d", (int)lround(wxTemp));
    dma->setTextColor(C(255, 255, 255));
    dma->setCursor(px + 38, 18);
    dma->print(tmp);
    int dx = px + 38 + strlen(tmp) * 6 + 1;
    dma->drawCircle(dx, 19, 1, C(255, 255, 255));   // petit "degre"
  }
}


// Redessine SEULEMENT les panneaux qui montrent la meteo (liste memorisee par
// le dernier render() complet), sans toucher au reste de l'ecran. Utilise pour
// l'animation pluie/neige : evite le scintillement plein-ecran, confine le
// redessin repete a la seule zone qui change reellement.
// 7.1.0 : tous les sports eteints -> ecran meteo complet. 1er panneau : heure, humidite, icone et
// temperature ; les autres : 3 jours (cfgWxMode 0) ou les prochaines heures, aux 3 h (cfgWxMode 1).
void drawWeatherFull() {
  struct tm t; char hm[6] = "--:--";
  if (getLocalTime(&t, 20)) strftime(hm, sizeof(hm), "%H:%M", &t);
  dma->setTextSize(1);
  dma->setTextColor(C(255, 255, 255)); dma->setCursor(1, 1); dma->print(hm);
  if (wxHum >= 0) {
    char h[6]; snprintf(h, sizeof(h), "%d%%", wxHum);
    dma->setTextColor(C(120, 180, 255)); dma->setCursor(63 - strlen(h) * 6, 1); dma->print(h);
  }
  drawWxIcon(13, 20, wxValid ? wxCategory(wxCode, wxIsDay) : WX_CLOUD);
  if (wxValid) {
    char tmp[6]; snprintf(tmp, sizeof(tmp), "%d", (int)lround(wxTemp));
    dma->setTextSize(2); dma->setTextColor(C(255, 255, 255)); dma->setCursor(30, 15); dma->print(tmp); dma->setTextSize(1);
    int dx = 30 + strlen(tmp) * 12 + 2;
    dma->drawCircle(dx, 17, 2, C(255, 255, 255));
  }
  static const char* DFR[7] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
  static const char* DEN[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  uint16_t lab = C(158, 202, 255), wh = C(255, 255, 255);
  int room = W - 64;
  if (cfgWxMode == 0) {
    int cols = min(3, min((int)wxDayN, room / 64)); if (cols <= 0) return;   // un panneau par jour, 3 jours
    int cw = room / cols;
    uint16_t gr = C(150, 150, 155);
    for (int i = 0; i < cols; i++) {
      int x0 = 64 + i * cw + (cw - 64) / 2;
      const char* n = (cfgLang == 0 ? DFR : DEN)[wxDayWd[i] % 7];
      dma->setTextColor(lab); dma->setCursor(x0 + 2, 1); dma->print(n);
      drawWxIcon(x0 + 14, 20, wxCategory(wxDayCode[i], true));
      char s[6];
      snprintf(s, sizeof(s), "%d", wxDayMax[i]);
      dma->setTextColor(wh); dma->setCursor(x0 + 34, 9); dma->print(s);
      dma->drawCircle(x0 + 34 + strlen(s) * 6 + 1, 10, 1, wh);
      snprintf(s, sizeof(s), "%d", wxDayMin[i]);
      dma->setTextColor(gr); dma->setCursor(x0 + 34, 20); dma->print(s);
      dma->drawCircle(x0 + 34 + strlen(s) * 6 + 1, 21, 1, gr);
    }
  } else {
    int cols = min((int)wxHrN, room / 32); if (cols <= 0) return;
    int cw = room / cols;
    for (int i = 0; i < cols; i++) {
      int x0 = 64 + i * cw;
      char h[5]; snprintf(h, sizeof(h), "%02dh", wxHrH[i]);
      dma->setTextColor(lab); dma->setCursor(x0 + (cw - 18) / 2, 0); dma->print(h);
      drawWxIcon(x0 + cw / 2, 14, wxCategory(wxHrCode[i], wxHrDay[i]));
      char s[6]; snprintf(s, sizeof(s), "%d", wxHrT[i]);
      int tx = x0 + (cw - (int)strlen(s) * 6 - 3) / 2;
      dma->setTextColor(wh); dma->setCursor(tx, 24); dma->print(s);
      dma->drawCircle(tx + strlen(s) * 6 + 1, 25, 1, wh);
    }
  }
}

void renderWeatherOnly() {
  if (!screenOn()) return;
  if (!anySportOn() || wxOverride()) {   // ecran meteo complet : redessine tout (icones animees)
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
    dma->fillScreen(0); drawWeatherFull();
    xSemaphoreGive(dataMutex);
    return;
  }
  if (wxPanelCount == 0) return;
  if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
  for (int i = 0; i < wxPanelCount; i++) {
    int px = wxPanels[i];
    dma->fillRect(px, 0, 64, 32, 0);   // efface SEULEMENT ce panneau (pas tout l'ecran)
    drawWeatherClock(px);
  }
  xSemaphoreGive(dataMutex);
}

// Chrono NHL "live" : fait descendre le temps restant seconde par seconde entre
// deux fetchs (30 s), comme sur un vrai tableau. Redessine SEULEMENT la zone du
// chrono (pas de fillScreen -> pas de scintillement). Ne fait rien pendant un
// entracte ou si le chrono est arrete (clock.running=false) ; a chaque fetch
// l'API recale la valeur.
// draw = false en defilement : met seulement le texte a jour, scrollTask le dessine a sa prochaine image.
void tickNhlClock(bool draw) {
  if (!screenOn() || nhlClockPx < 0) return;
  if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  if (nhlClockIdx >= 0 && nhlClockIdx < gameCountNHL) {
    GameNHL& g = gamesNHL[nhlClockIdx];
    if (g.state == 1 && !g.intermission && g.clockRunning && g.clockSecs >= 0 &&
        strcmp(g.homeAbbr, nhlClockHome) == 0) {
      long el  = (long)((millis() - g.clockSyncMs) / 1000UL);
      long rem = g.clockSecs - el;
      if (rem < 0) rem = 0;                       // reste a 00:00 jusqu'au prochain fetch
      char buf[16];
      snprintf(buf, sizeof(buf), "%02ld:%02ld", rem / 60, rem % 60);
      if (strcmp(buf, g.clockStr) != 0) {
        strncpy(g.clockStr, buf, 5); g.clockStr[5] = 0;
        if (draw) {
        dma->fillRect(nhlClockPx + 48, 20, 32, 8, 0);       // efface seulement le chrono
        dma->setTextSize(1);
        dma->setTextColor(C(255, 255, 255));
        dma->setCursor(nhlClockPx + 64 - (int)(strlen(buf) * 6) / 2, 20);   // meme position que drawCenterLiveNHL()
        dma->print(buf);
        }
      }
    }
  }
  xSemaphoreGive(dataMutex);
}

// ====================== ANIMATION VICTOIRE ======================
// Le favori gagne : meme sequence que le but LNH avec VICTOIRE, logo et couleur de l'equipe.
// Ligue (goalReq.sport) dans l'ordre NSPORT : 0 NHL, 1 MLB, 2 NFL, 3 NBA, 4 NCAA, 5 PWHL, 6 CFL, 7 EPL, 8 AHL.
// MLB : abbr = id numerique de l'equipe (logo et couleur sont indexes par id).
const uint16_t* winLogo(int sp, const char* ab, int& ln) {
  ln = 20;
  switch (sp) {
    case 0: ln = NHL_LOGO_W; return nhlLogoForDisplay(ab);
    case 1: ln = MLB_LOGO_W; return mlbLogoById(atoi(ab));
    case 2: return nflLogoByAbbrev(ab);
    case 3: return nbaLogoByAbbrev(ab);
    case 4: return ncaaLogo(ab);
    case 5: return pwhlLogoByAbbrev(ab);
    case 6: return cflLogo(ab);
    case 7: return eplLogo(ab);
    case 8: return ahlLogo(ab);
    case 9: return lhjmqLogoByAbbrev(ab);
  }
  return nullptr;
}
uint32_t winRGB(int sp, const char* ab) {
  switch (sp) {
    case 0: return nhlTeamRGB(ab);
    case 1: return mlbTeamRGB(atoi(ab));
    case 2: { uint32_t p = nflTeamRGB(ab); for (auto& e : ANIM_NFL_COL) if (strcmp(e.a, ab) == 0) p = e.p; return p; }
    case 3: return nbaTeamRGB(ab);
    case 5: return pwhlTeamRGB(ab);
    case 6: return cflTeamRGB(ab);
    case 7: return eplTeamRGB(ab);
    case 8: return ahlTeamRGB(ab);
    case 9: return lhjmqTeamRGB(ab);
  }
  // NCAA : pas de table de couleurs -> moyenne des pixels colores du logo
  int ln; const uint16_t* lg = winLogo(sp, ab, ln);
  uint32_t r = 0, g = 0, b = 0, n = 0;
  for (int i = 0; lg && i < ln * ln; i++) {
    uint16_t v = lg[i];
    int R = (v >> 11) << 3, G = ((v >> 5) & 63) << 2, B = (v & 31) << 3;
    int mx = max(R, max(G, B)), mn = min(R, min(G, B));
    if (mx < 60 || mx - mn < 50) continue;           // noir, blanc et gris ignores
    r += R; g += G; b += B; n++;
  }
  return n ? (r / n) << 16 | (g / n) << 8 | (b / n) : 0x203080;
}

// Un match du favori vu EN DIRECT puis FINAL -> victoire si le favori mene (une seule fois par match).
// Lu sur les tableaux affiches : la LNH passe donc apres le delai tele, comme les buts.
// Match deja final au demarrage : jamais vu en direct -> pas d'animation.
struct WinSeen { uint8_t sp; uint32_t key; };
static WinSeen winSeen[12];
static int winSeenN = 0;
static void winGame(int sp, const char* a, const char* h, int as, int hs, uint8_t st,
                    bool favH, bool favA, const char* fav, const char* status) {
  if (!favH && !favA) return;
  uint32_t key = sp;
  for (const char* q = a; *q; q++) key = key * 31 + *q;
  key = key * 31 + '@';
  for (const char* q = h; *q; q++) key = key * 31 + *q;
  int i = 0;
  while (i < winSeenN && !(winSeen[i].sp == sp && winSeen[i].key == key)) i++;
  if (st == 1 && i == winSeenN) {
    if (winSeenN == 12) { memmove(winSeen, winSeen + 1, sizeof(WinSeen) * 11); winSeenN--; }
    winSeen[winSeenN++] = {(uint8_t)sp, key};
  } else if (st == 2 && i < winSeenN) {
    if (goalReq.pending || anim.active) return;     // animation en cours : on reessaie au prochain tour
    memmove(winSeen + i, winSeen + i + 1, sizeof(WinSeen) * (winSeenN - i - 1)); winSeenN--;
    int f = favH ? hs : as, o = favH ? as : hs;
    if (f <= o) return;                             // defaite ou nul
    const char* opp = favH ? a : h;
    if (sp == 1) {                                  // MLB : abreviations depuis les ids
      snprintf(goalReq.score, sizeof(goalReq.score), "%s %d - %d %s", mlbAbbrById(atoi(fav)), f, o, mlbAbbrById(atoi(opp)));
    } else snprintf(goalReq.score, sizeof(goalReq.score), "%s %d - %d %s", fav, f, o, opp);
    strncpy(goalReq.abbr, fav, sizeof(goalReq.abbr) - 1); goalReq.abbr[sizeof(goalReq.abbr) - 1] = 0;
    strncpy(goalReq.who, status, sizeof(goalReq.who) - 1); goalReq.who[sizeof(goalReq.who) - 1] = 0;
    goalReq.sport = sp; goalReq.kind = 2; goalReq.pending = true;
    logAdd(String("VICTOIRE ") + goalReq.score);
  }
}
static void winEspn(int sp, const GameESPN* g, int n, const char* fav) {
  for (int i = 0; i < n; i++)
    winGame(sp, g[i].awayAbbr, g[i].homeAbbr, g[i].awayScore, g[i].homeScore, g[i].state,
            strcmp(g[i].homeAbbr, fav) == 0, strcmp(g[i].awayAbbr, fav) == 0, fav, g[i].wasOT ? "F/OT" : "FINAL");
}
// Appelee par loop() ~ chaque seconde. Ligue a off : pas d'animation (elle est lue pour la page seulement).
void winScan() {
  if (!cfgWinAnim) return;
  if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(20)) != pdTRUE) return;
  if (cfgSportNHL && cfgFavTeamNHL[0])
    for (int i = 0; i < gameCountNHL; i++) {
      const GameNHL& g = gamesNHL[i];
      winGame(0, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, strcmp(g.homeAbbr, cfgFavTeamNHL) == 0,
              strcmp(g.awayAbbr, cfgFavTeamNHL) == 0, cfgFavTeamNHL, g.wasSO ? "F/TB" : g.wasOT ? "F/OT" : "FINAL");
    }
  if (cfgSportMLB && cfgFavTeam > 0) {
    char fav[6]; snprintf(fav, sizeof(fav), "%d", cfgFavTeam);
    for (int i = 0; i < gameCount; i++) {
      const Game& g = games[i];
      char a[6], h[6], st[8];
      snprintf(a, sizeof(a), "%d", g.awayId); snprintf(h, sizeof(h), "%d", g.homeId);
      if (g.inning > 9) snprintf(st, sizeof(st), "F/%d", g.inning); else strcpy(st, "FINAL");
      winGame(1, a, h, g.awayScore, g.homeScore, g.state, g.homeId == cfgFavTeam, g.awayId == cfgFavTeam, fav, st);
    }
  }
  if (cfgSportNFL && cfgFavTeamNFL[0]) winEspn(2, gamesNFL, gameCountNFL, cfgFavTeamNFL);
  if (cfgSportNBA && cfgFavTeamNBA[0]) winEspn(3, gamesNBA, gameCountNBA, cfgFavTeamNBA);
  if (cfgSportNCAA)                                // plusieurs favoris : deux favoris face a face -> le gagnant
    for (int i = 0; i < gameCountNCAA; i++) {
      const GameNCAA& g = gamesNCAA[i];
      bool fh = false, fa = false;
      for (int k = 0; k < 7; k++) if (ncaaFavActive(k)) { fh |= !strcmp(g.homeAbbr, cfgFavNCAA[k]); fa |= !strcmp(g.awayAbbr, cfgFavNCAA[k]); }
      if (fh && fa) { fh = g.homeScore > g.awayScore; fa = !fh; }
      winGame(4, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, fh, fa, fh ? g.homeAbbr : g.awayAbbr, g.wasOT ? "F/OT" : "FINAL");
    }
  if (cfgSportPWHL && cfgFavTeamPWHL[0])
    for (int i = 0; i < gameCountPWHL; i++) {
      const GamePWHL& g = gamesPWHL[i];
      winGame(5, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, strcmp(g.homeAbbr, cfgFavTeamPWHL) == 0,
              strcmp(g.awayAbbr, cfgFavTeamPWHL) == 0, cfgFavTeamPWHL, g.wasSO ? "F/TB" : g.wasOT ? "F/OT" : "FINAL");
    }
  if (cfgSportCFL && cfgFavTeamCFL[0]) winEspn(6, gamesCFL, gameCountCFL, cfgFavTeamCFL);
  if (cfgSportEPL && cfgFavTeamEPL[0]) winEspn(7, gamesEPL, gameCountEPL, cfgFavTeamEPL);
  if (cfgSportAHL && cfgFavTeamAHL[0])
    for (int i = 0; i < gameCountAHL; i++) {
      const GamePWHL& g = gamesAHL[i];
      winGame(8, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, strcmp(g.homeAbbr, cfgFavTeamAHL) == 0,
              strcmp(g.awayAbbr, cfgFavTeamAHL) == 0, cfgFavTeamAHL, g.wasSO ? "F/TB" : g.wasOT ? "F/OT" : "FINAL");
    }
  if (cfgSportLHJMQ && cfgFavTeamLHJMQ[0])
    for (int i = 0; i < gameCountLHJMQ; i++) {
      const GamePWHL& g = gamesLHJMQ[i];
      winGame(9, g.awayAbbr, g.homeAbbr, g.awayScore, g.homeScore, g.state, strcmp(g.homeAbbr, cfgFavTeamLHJMQ) == 0,
              strcmp(g.awayAbbr, cfgFavTeamLHJMQ) == 0, cfgFavTeamLHJMQ, g.wasSO ? "F/TB" : g.wasOT ? "F/OT" : "FINAL");
    }
  xSemaphoreGive(dataMutex);
}
