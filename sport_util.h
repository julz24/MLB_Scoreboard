// ============================================================
//  sport_util.h - fonctions generiques partagees par les sports
//  Ce sont des templates, places dans un .h plutot que dans un .ino :
//  le generateur de prototypes de l'IDE Arduino gere mal les templates.
//  Ils fonctionnent avec toute structure de match qui possede les champs
//  state / awayAbbr / homeAbbr (GameNHL, GamePWHL, GameESPN...).
// ============================================================
#pragma once
#include <Arduino.h>

// Vrai si au moins un match du tableau est en direct (state == 1).
template <typename G>
bool anyLive(const G* g, int n) {
  for (int i = 0; i < n; i++) if (g[i].state == 1) return true;
  return false;
}

// Vrai si un match "pas commence" a deja passe son heure de debut (depuis
// moins de 3 h) : l'API le montre encore a venir, mais il commence. On
// rafraichit alors vite pour attraper le debut, au lieu d'attendre 15 min.
// nowMin = minutes locales (meme fuseau que timeStr), -1 si heure inconnue.
template <typename G>
bool anyDue(const G* g, int n, int nowMin) {
  if (nowMin < 0) return false;
  for (int i = 0; i < n; i++) {
    if (g[i].state != 0 || g[i].timeStr[2] != ':') continue;
    int d = nowMin - (atoi(g[i].timeStr) * 60 + atoi(g[i].timeStr + 3));
    if (d >= 0 && d < 180) return true;
  }
  return false;
}

// Construit la rotation d'un sport identifie par abreviation :
//   favIdx   = index du 1er match du favori (-1 = aucun ; fav "" = pas de favori)
//   rot[]    = index des autres matchs (seulement ceux en direct si liveOnly)
//   rotBase  = ramene dans les limites du nouveau rotCount
template <typename G>
void buildRotAbbr(const G* g, int n, const char* fav, bool liveOnly, bool favOnly,
                  int& favIdx, int* rot, int& rotCount, int& rotBase) {
  favIdx = -1;
  rotCount = 0;
  for (int i = 0; i < n; i++) {
    bool isFav = fav[0] && (strcmp(g[i].awayAbbr, fav) == 0 || strcmp(g[i].homeAbbr, fav) == 0);
    if (isFav && favIdx < 0) { favIdx = i; continue; }
    if (favOnly && !isFav) continue;                // 9.2.0 : favori seulement
    if (liveOnly && g[i].state != 1) continue;
    rot[rotCount++] = i;
  }
  rotBase = (rotCount > 0) ? rotBase % rotCount : 0;
}
