/**
 * @file AfficheurExterne.h
 * @brief Interface publique de la tâche FreeRTOS d'affichage externe (afficheur 8x40 + voyant 8x8).
 * @details Module autonome conçu pour être intégré facilement avec les autres tâches du projet :
 *            - Aucune variable partagée : toutes les consignes passent par des boîtes aux lettres
 *              FreeRTOS (files de longueur 1) et réveillent la tâche par notification.
 *            - Aucune dépendance à M5Unified ou à la logique de course.
 *            - Toutes les fonctions ci-dessous sont non bloquantes et thread-safe
 *              (appelables depuis n'importe quelle tâche FreeRTOS, hors ISR).
 *
 *          Rôles des matrices :
 *            - Matrice 8x40 : affichage (chronomètre « S.CC », textes « READY », « FAUX DEPART », ...)
 *            - Matrice 8x8  : voyant lumineux (couleur fixe, clignotant ou éteint)
 */

#pragma once

#include <Arduino.h>
#include "MatriceLogique.h"

/* ------------------------------------------------------------------------- */
/*  Démarrage                                                                */
/* ------------------------------------------------------------------------- */

/**
 * @brief Initialise les pilotes de LED et démarre la tâche FreeRTOS d'affichage externe.
 * @details À appeler une seule fois dans setup(). Les appels suivants sont ignorés.
 *
 * @return true si la tâche est démarrée (ou l'était déjà), false en cas d'échec
 */
bool demarrerAfficheurExterne(void);

/* ------------------------------------------------------------------------- */
/*  Afficheur 8 x 40 (chronomètre et textes)                                 */
/* ------------------------------------------------------------------------- */

/**
 * @brief Affiche un temps au format « S.CC » centré sur la matrice 8x40 (ex. 7.34).
 *
 * @param centiemes : Temps en centièmes de seconde (saturé à 999.99)
 * @param couleur : Couleur d'affichage (ex. COULEUR_BLEU, COULEUR_VERT, COULEUR_ROUGE)
 * @return true si la consigne a été transmise, false si la tâche n'est pas démarrée
 */
bool afficherTempsExterne(uint32_t centiemes, Couleur_t couleur);

/**
 * @brief Affiche un texte sur la matrice 8x40 (centré, ou défilant s'il dépasse 40 px).
 *
 * @param texte : Chaîne terminée par '\0' (non NULL)
 * @param couleur : Couleur du texte
 * @return true si la consigne a été transmise, false si texte NULL ou tâche non démarrée
 */
bool afficherTexteExterne(const char *texte, Couleur_t couleur);

/**
 * @brief Éteint la matrice d'affichage 8x40.
 *
 * @return true si la consigne a été transmise
 */
bool eteindreAfficheurExterne(void);

/* ------------------------------------------------------------------------- */
/*  Voyant 8 x 8                                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Allume le voyant 8x8 en continu avec une couleur unie.
 *
 * @param couleur : Couleur du voyant (ex. COULEUR_ROUGE, COULEUR_ORANGE, COULEUR_VERT)
 * @return true si la consigne a été transmise
 */
bool allumerVoyantExterne(Couleur_t couleur);

/**
 * @brief Fait clignoter le voyant 8x8 (ex. faux départ).
 *
 * @param couleur : Couleur du clignotement
 * @param periodeMs : Période complète en ms (0 = allumé fixe)
 * @return true si la consigne a été transmise
 */
bool faireClignoterVoyantExterne(Couleur_t couleur, uint16_t periodeMs);

/**
 * @brief Éteint le voyant 8x8.
 *
 * @return true si la consigne a été transmise
 */
bool eteindreVoyantExterne(void);

/* ------------------------------------------------------------------------- */
/*  Luminosité (0 à 100 %)                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Règle la luminosité des deux matrices (afficheur 8x40 et voyant 8x8).
 *
 * @param pourcentage : Luminosité souhaitée de 0 à 100 % (saturée à 100 %)
 * @return true si la consigne a été transmise
 */
bool reglerLuminositeExterne(uint8_t pourcentage);

/**
 * @brief Règle uniquement la luminosité de l'afficheur 8x40.
 *
 * @param pourcentage : Luminosité souhaitée de 0 à 100 % (saturée à 100 %)
 * @return true si la consigne a été transmise
 */
bool reglerLuminositeAfficheur(uint8_t pourcentage);

/**
 * @brief Règle uniquement la luminosité du voyant 8x8.
 *
 * @param pourcentage : Luminosité souhaitée de 0 à 100 % (saturée à 100 %)
 * @return true si la consigne a été transmise
 */
bool reglerLuminositeVoyant(uint8_t pourcentage);
