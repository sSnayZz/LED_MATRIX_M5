/**
 * @file AfficheurExterne.h
 * @brief Tâche FreeRTOS de gestion de l'afficheur géant extérieur et du voyant « LED_MATRIX ».
 * @details Étudiant D - Pôle 2 « Communications & Affichages externes ».
 *
 *          Principe de communication (aucune variable partagée entre tâches) :
 *            - Deux « boîtes aux lettres » FreeRTOS (files de longueur 1 écrites avec
 *              xQueueOverwrite) contiennent l'état demandé de l'afficheur et du voyant.
 *              L'émetteur n'est jamais bloqué et seule la dernière consigne compte :
 *              la tâche « Gestion course » peut envoyer le temps toutes les 10 ms sans
 *              risque de saturer une file.
 *            - Après chaque écriture, une notification directe (xTaskNotifyGive) réveille
 *              la tâche d'affichage, qui dort le reste du temps (ulTaskNotifyTake).
 *
 *          Toutes les fonctions publiques ci-dessous sont « thread-safe » et peuvent être
 *          appelées depuis n'importe quelle tâche (pas depuis une ISR).
 */

#pragma once

#include <Arduino.h>
#include "MatriceLogique.h"

#define TAILLE_TEXTE_MAX 24 ///< Taille maximale d'un texte (avec '\0'). Au-delà de 40 px, le texte défile.

/**
 * @brief Mode de fonctionnement de l'afficheur 8x40.
 */
typedef enum
{
    AFFICHEUR_ETEINT = 0, ///< Toutes les LED éteintes
    AFFICHEUR_TEXTE,      ///< Affiche un texte (centré, ou défilant s'il est trop long)
    AFFICHEUR_TEMPS,      ///< Affiche un temps au format « S.CC »
    AFFICHEUR_MIRE        ///< Mire de test du câblage (chenillard dans l'ordre de la chaîne)
} ModeAfficheur_t;

/**
 * @brief Consigne complète d'affichage pour l'afficheur 8x40.
 */
typedef struct
{
    ModeAfficheur_t mode;               ///< Mode d'affichage
    char texte[TAILLE_TEXTE_MAX];       ///< Texte à afficher (mode AFFICHEUR_TEXTE)
    uint32_t tempsCentiemes;            ///< Temps à afficher (mode AFFICHEUR_TEMPS)
    Couleur_t couleur;                  ///< Couleur du texte / du temps
    uint16_t periodeClignotementMs;     ///< 0 = fixe, sinon période de clignotement
} ContenuAfficheur_t;

/**
 * @brief Mode de fonctionnement du voyant 8x8.
 */
typedef enum
{
    VOYANT_ETEINT = 0, ///< Voyant éteint
    VOYANT_FIXE,       ///< Voyant allumé en continu
    VOYANT_CLIGNOTANT  ///< Voyant clignotant (période réglable)
} ModeVoyant_t;

/**
 * @brief Consigne complète pour le voyant 8x8.
 */
typedef struct
{
    ModeVoyant_t mode;              ///< Mode du voyant
    Couleur_t couleur;              ///< Couleur du voyant
    uint16_t periodeClignotementMs; ///< Période de clignotement (mode VOYANT_CLIGNOTANT)
} EtatVoyant_t;

/* ------------------------------------------------------------------------- */
/*  Démarrage                                                                */
/* ------------------------------------------------------------------------- */

/**
 * @brief Crée les files, initialise les pilotes de LED et démarre la tâche d'affichage.
 * @details À appeler une seule fois, au démarrage (setup). Les appels suivants sont ignorés.
 *
 * @return true si la tâche est démarrée (ou l'était déjà), false en cas d'échec d'allocation
 */
bool demarrerAfficheurExterne(void);

/**
 * @brief Indique si la tâche d'affichage externe est démarrée.
 *
 * @return true si la tâche tourne
 */
bool afficheurExterneEstDemarre(void);

/* ------------------------------------------------------------------------- */
/*  Afficheur 8 x 40                                                         */
/* ------------------------------------------------------------------------- */

/**
 * @brief Envoie une consigne complète à l'afficheur (non bloquant).
 *
 * @param contenu : Consigne à appliquer (copiée)
 * @return true si la consigne a été transmise, false si contenu NULL ou tâche non démarrée
 */
bool envoyerContenuAfficheur(const ContenuAfficheur_t *contenu);

/**
 * @brief Affiche un temps au format « S.CC » (ex. 7.34).
 *
 * @param centiemes : Temps en centièmes de seconde
 * @param couleur : Couleur d'affichage (bleu en course, vert/rouge à l'arrivée)
 * @return true si la consigne a été transmise
 */
bool afficherTempsExterne(uint32_t centiemes, Couleur_t couleur);

/**
 * @brief Affiche un texte fixe (centré) ou défilant s'il dépasse la largeur de l'afficheur.
 *
 * @param texte : Texte (tronqué à TAILLE_TEXTE_MAX - 1 caractères)
 * @param couleur : Couleur du texte
 * @return true si la consigne a été transmise, false si texte NULL ou tâche non démarrée
 */
bool afficherTexteExterne(const char *texte, Couleur_t couleur);

/**
 * @brief Affiche un texte clignotant.
 *
 * @param texte : Texte (tronqué à TAILLE_TEXTE_MAX - 1 caractères)
 * @param couleur : Couleur du texte
 * @param periodeMs : Période de clignotement en ms
 * @return true si la consigne a été transmise
 */
bool afficherTexteClignotantExterne(const char *texte, Couleur_t couleur, uint16_t periodeMs);

/**
 * @brief Éteint l'afficheur.
 *
 * @return true si la consigne a été transmise
 */
bool eteindreAfficheurExterne(void);

/**
 * @brief Lance la mire de test du câblage (LED n°0 en rouge, chenillard vert dans l'ordre de la chaîne).
 *
 * @return true si la consigne a été transmise
 */
bool afficherMireExterne(void);

/* ------------------------------------------------------------------------- */
/*  Voyant 8 x 8                                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Envoie une consigne complète au voyant (non bloquant).
 *
 * @param etat : Consigne à appliquer (copiée)
 * @return true si la consigne a été transmise, false si etat NULL ou tâche non démarrée
 */
bool envoyerEtatVoyant(const EtatVoyant_t *etat);

/**
 * @brief Allume le voyant en continu.
 *
 * @param couleur : Couleur (rouge : absent, orange : présent, vert/rouge : résultat)
 * @return true si la consigne a été transmise
 */
bool allumerVoyantExterne(Couleur_t couleur);

/**
 * @brief Fait clignoter le voyant (ex. faux départ).
 *
 * @param couleur : Couleur du clignotement
 * @param periodeMs : Période complète en ms
 * @return true si la consigne a été transmise
 */
bool faireClignoterVoyantExterne(Couleur_t couleur, uint16_t periodeMs);

/**
 * @brief Éteint le voyant.
 *
 * @return true si la consigne a été transmise
 */
bool eteindreVoyantExterne(void);

/* ------------------------------------------------------------------------- */
/*  Réglages                                                                 */
/* ------------------------------------------------------------------------- */

/**
 * @brief Règle la luminosité globale des deux matrices (non bloquant).
 *
 * @param luminosite : 0..255 (la puissance reste de toute façon limitée, cf. AfficheurConfig.h)
 * @return true si la consigne a été transmise
 */
bool reglerLuminositeExterne(uint8_t luminosite);
