/**
 * @file AfficheurConfig.h
 * @brief Paramètres matériels de l'afficheur 8x40 et du voyant 8x8.
 * @details Toutes les valeurs dépendant du câblage et de la luminosité sont regroupées ici :
 *          en cas de changement de broche, de dalle ou de luminosité par défaut,
 *          seul ce fichier doit être modifié.
 *
 *          Matériel :
 *            - Afficheur : dalle souple WS2812B 8 x 40 LED (320 LED) -> chrono, textes
 *            - Voyant    : matrice WS2812B 8 x 8 LED (64 LED) -> voyant de couleur unie
 *          Chaque matrice possède sa propre ligne de données (DIN) pour pouvoir
 *          être rafraîchie indépendamment.
 */

#pragma once

/* ----------------------------- Broches ---------------------------------- */
// Port A (rouge) du M5Stack Core2 : GPIO32 / GPIO33.
// GPIO25 est évité : utilisé par la barre de LED RGB interne (M5GO Bottom2).
#define BROCHE_AFFICHEUR 32 ///< Ligne DIN de l'afficheur 8x40
#define BROCHE_VOYANT 33    ///< Ligne DIN du voyant 8x8

/* -------------------------- Afficheur 8 x 40 ---------------------------- */
#define AFFICHEUR_LARGEUR 40 ///< Nombre de colonnes de la matrice chronomètre
#define AFFICHEUR_HAUTEUR 8 ///< Nombre de lignes de la matrice chronomètre
#define AFFICHEUR_NB_LED (AFFICHEUR_LARGEUR * AFFICHEUR_HAUTEUR) ///< Total : 320 LED
// Câblage typique des dalles souples 8xN : colonnes en zigzag, LED n°0 en haut à gauche.
#define AFFICHEUR_CABLAGE_PAR_COLONNE true ///< Adressage colonne par colonne
#define AFFICHEUR_SERPENTIN true ///< Une colonne sur deux est parcourue en sens inverse
#define AFFICHEUR_ORIGINE_DROITE false ///< Première LED située à gauche
#define AFFICHEUR_ORIGINE_BAS false ///< Première LED située en haut

/* ---------------------------- Voyant 8 x 8 ------------------------------ */
// Le voyant est toujours allumé d'une couleur unie : aucun mapping (x, y) nécessaire.
#define VOYANT_NB_LED 64 ///< Total : 64 LED

/* ------------------------ Luminosité / énergie -------------------------- */
// Pour régler la luminosité au démarrage, modifier simplement la valeur ci-dessous (0..100 %).
// En cours d'exécution, utiliser reglerLuminositeExterne() / Afficheur / Voyant.
#define LUMINOSITE_PAR_DEFAUT_PCT 20  ///< Luminosité initiale (0..100 %)
#define TENSION_ALIMENTATION_V 5      ///< Tension d'alimentation des matrices (V)
#define COURANT_MAX_AFFICHEUR_MA 2000 ///< Limite de courant afficheur en mA (0 = illimité)
#define COURANT_MAX_VOYANT_MA 500     ///< Limite de courant voyant en mA (0 = illimité)

/* ----------------------------- Tâche RTOS ------------------------------- */
#define TACHE_AFFICHEUR_NOM "AfficheurExt"
#define TACHE_AFFICHEUR_PILE 4096     ///< Taille de pile (octets)
#define TACHE_AFFICHEUR_PRIORITE 2    ///< Inférieure à la gestion course (temps réel)
#define TACHE_AFFICHEUR_COEUR 1

/* ------------------------------ Rendu ----------------------------------- */
#define PERIODE_RAFRAICHISSEMENT_MIN_MS 20 ///< 50 Hz max (trame de 320 LED ~ 10 ms)
#define PERIODE_DEFILEMENT_MS 60           ///< Durée d'un pas de défilement d'un texte long
#define TEXTE_LIGNE_HAUT 0                 ///< Ligne du haut du texte (police 7 px sur 8)
