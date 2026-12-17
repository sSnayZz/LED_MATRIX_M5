/**
 * @file AfficheurConfig.h
 * @brief Paramètres matériels de l'afficheur 8x40 et du voyant 8x8.
 * @details Toutes les valeurs dépendant du câblage et de la luminosité sont regroupées ici :
 *          en cas de changement de broche, de dalle ou de luminosité par défaut,
 *          seul ce fichier doit être modifié.
 *
 *          Matériel (chaînage série sur une seule ligne DIN = GPIO32) :
 *            - Voyant    : matrice WS2812B 8 x 8 LED  (64 LED,  index 0..63)    -> voyant de couleur unie
 *            - Afficheur : dalle souple WS2812B 8 x 40 LED (320 LED, index 64..383) -> chrono, textes
 *          Les deux matrices sont chaînées (GPIO32 -> DIN 8x8 -> DOUT -> DIN 8x40),
 *          mais pilotées de façon totalement indépendante par tranches dans le tampon LED.
 */

#pragma once

/* ----------------------------- Broches ---------------------------------- */
// Port A (rouge) du M5Stack Core2 : GPIO32 (fil jaune) pilote la chaîne complète.
// Chaînage physique : GPIO32 -> DIN Voyant 8x8 (0..63) -> DOUT -> DIN Afficheur 8x40 (64..383).
// GPIO25 est évité : utilisé par la barre de LED RGB interne (M5GO Bottom2).
#define BROCHE_LED_MATRIX 32 ///< Ligne DIN unique de la chaîne 8x8 + 8x40

/* ---------------------------- Voyant 8 x 8 ------------------------------ */
// Le voyant est en tête de chaîne (index 0..63) et toujours allumé d'une couleur unie.
#define VOYANT_DEBUT_LED 0
#define VOYANT_NB_LED 64 ///< Total : 64 LED

/* -------------------------- Afficheur 8 x 40 ---------------------------- */
// L'afficheur est chaîné après le voyant 8x8 (index 64..383).
#define AFFICHEUR_LARGEUR 40 ///< Nombre de colonnes de la matrice chronomètre
#define AFFICHEUR_HAUTEUR 8 ///< Nombre de lignes de la matrice chronomètre
#define AFFICHEUR_DEBUT_LED VOYANT_NB_LED ///< Index de départ de l'afficheur 8x40
#define AFFICHEUR_NB_LED (AFFICHEUR_LARGEUR * AFFICHEUR_HAUTEUR) ///< Total : 320 LED
#define TOTAL_NB_LED (VOYANT_NB_LED + AFFICHEUR_NB_LED) ///< Total chaîne : 384 LED
// Câblage typique des dalles souples 8xN : colonnes en zigzag, LED n°0 en haut à gauche.
#define AFFICHEUR_CABLAGE_PAR_COLONNE true ///< Adressage colonne par colonne
#define AFFICHEUR_SERPENTIN true ///< Une colonne sur deux est parcourue en sens inverse
#define AFFICHEUR_ORIGINE_DROITE false ///< Première LED située à gauche
#define AFFICHEUR_ORIGINE_BAS false ///< Première LED située en haut

/* ------------------------ Luminosité / énergie -------------------------- */
// Pour régler la luminosité au démarrage, modifier simplement la valeur ci-dessous (0..100 %).
// En cours d'exécution, utiliser reglerLuminositeExterne() / Afficheur / Voyant.
#define LUMINOSITE_PAR_DEFAUT_PCT 20 ///< Luminosité initiale (0..100 %)
#define TENSION_ALIMENTATION_V 5     ///< Tension d'alimentation des matrices (V)
#define COURANT_MAX_TOTAL_MA 2500    ///< Limite de courant globale (8x8 + 8x40) en mA (0 = illimité)

/* ----------------------------- Tâche RTOS ------------------------------- */
#define TACHE_AFFICHEUR_NOM "AfficheurExt"
#define TACHE_AFFICHEUR_PILE 4096     ///< Taille de pile (octets)
#define TACHE_AFFICHEUR_PRIORITE 2    ///< Inférieure à la gestion course (temps réel)
#define TACHE_AFFICHEUR_COEUR 1

/* ------------------------------ Rendu ----------------------------------- */
#define PERIODE_RAFRAICHISSEMENT_MIN_MS 20 ///< 50 Hz max (trame de 320 LED ~ 10 ms)
#define PERIODE_DEFILEMENT_MS 60           ///< Durée d'un pas de défilement d'un texte long
#define TEXTE_LIGNE_HAUT 0                 ///< Ligne du haut du texte (police 7 px sur 8)
#define AFFICHEUR_DECALAGE_X (-3)          ///< Décalage horizontal (3 LED vers la gauche) pour éviter la coupure à droite
