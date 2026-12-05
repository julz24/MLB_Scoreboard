// Matchs a venir (t9_matchs_a_venir.ino, version 4.2.0) : types partages.
#pragma once
#include <time.h>
struct NextFav { time_t start; char team[6]; };   // prochain match du favori (start = 0 : inconnu / aucun)
#define UP_MAX 20
struct UpGame { time_t start; char a[6], h[6]; }; // MLB : ids en texte
struct UpDay { uint8_t n; UpGame g[UP_MAX]; };     // prochaine journee d'une ligue sans match aujourd'hui (page web)
// 7.1.0 : element de la bande qui defile (t2_rendu_rotation.ino). kind : 0 match, 1 prochain match du favori, 2 classement, 3 meteo, 4 logo de la ligue
struct ScrollItem { uint8_t kind; int8_t k; int16_t idx; };
