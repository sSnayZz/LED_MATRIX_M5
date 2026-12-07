/**
 * @file AfficheurConfig.h
 * @brief Paramètres matériels de l'afficheur géant et du voyant « LED_MATRIX ».
 * @details Toutes les valeurs dépendant du câblage sont regroupées ici : en cas de
 *          changement de broche ou de dalle, seul ce fichier doit être modifié.
 *
 *          Matériel :
 *            - Afficheur : dalle souple WS2812B 8 x 40 LED (320 LED)
 *            - Voyant    : matrice WS2812B 8 x 8 LED (64 LED)
 *          Chaque matrice possède sa propre ligne de données (DIN) pour pouvoir
 *          être rafraîchie indépendamment.
 */

#pragma once

/* ----------------------------- Broches ---------------------------------- */
// Port A (rouge) du M5Stack Core2 : GPIO32 / GPIO33.
// GPIO25 est évité : il est utilisé par la barre de LED RGB interne (M5GO Bottom2).
#define BROCHE_AFFICHEUR 32 ///< Ligne DIN de l'afficheur 8x40
#define BROCHE_VOYANT 33    ///< Ligne DIN du voyant 8x8

/* -------------------------- Afficheur 8 x 40 ---------------------------- */
#define AFFICHEUR_LARGEUR 40
#define AFFICHEUR_HAUTEUR 8
#define AFFICHEUR_NB_LED (AFFICHEUR_LARGEUR * AFFICHEUR_HAUTEUR)
// Câblage typique des dalles souples 8xN : colonnes en zigzag, LED n°0 en haut à gauche.
// /!\ À vérifier avec la mire de test (bouton C du programme de test).
#define AFFICHEUR_CABLAGE_PAR_COLONNE true
#define AFFICHEUR_SERPENTIN true
#define AFFICHEUR_ORIGINE_DROITE false
#define AFFICHEUR_ORIGINE_BAS false

/* ---------------------------- Voyant 8 x 8 ------------------------------ */
#define VOYANT_LARGEUR 8
#define VOYANT_HAUTEUR 8
#define VOYANT_NB_LED (VOYANT_LARGEUR * VOYANT_HAUTEUR)
#define VOYANT_CABLAGE_PAR_COLONNE false
#define VOYANT_SERPENTIN true
#define VOYANT_ORIGINE_DROITE false
#define VOYANT_ORIGINE_BAS false

/* ------------------------ Luminosité / énergie -------------------------- */
// 384 LED à pleine puissance consomment jusqu'à ~23 A : la luminosité et la puissance
// sont limitées pour rester compatibles avec l'alimentation utilisée.
#define LUMINOSITE_PAR_DEFAUT 40     ///< 0..255
#define TENSION_ALIMENTATION_V 5
#define COURANT_MAX_AFFICHEUR_MA 2000 ///< Budget de courant de l'afficheur
#define COURANT_MAX_VOYANT_MA 500     ///< Budget de courant du voyant

/* ----------------------------- Tâche RTOS ------------------------------- */
#define TACHE_AFFICHEUR_NOM "AfficheurExt"
#define TACHE_AFFICHEUR_PILE 4096     ///< Taille de pile (octets)
#define TACHE_AFFICHEUR_PRIORITE 2    ///< Inférieure à la gestion course (temps réel)
#define TACHE_AFFICHEUR_COEUR 1

/* ------------------------------ Rendu ----------------------------------- */
#define PERIODE_RAFRAICHISSEMENT_MIN_MS 20 ///< 50 Hz max (trame de 320 LED ~ 10 ms)
#define PERIODE_DEFILEMENT_MS 60           ///< Durée d'un pas de défilement du texte
#define TEXTE_LIGNE_HAUT 0                 ///< Ligne du haut du texte (police 7 px sur 8)
#define PERIODE_MIRE_MS 30                 ///< Durée d'allumage de chaque LED en mode mire
