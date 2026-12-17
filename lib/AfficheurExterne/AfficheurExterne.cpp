/**
 * @file AfficheurExterne.cpp
 * @brief Implémentation de la tâche FreeRTOS d'affichage externe (afficheur 8x40 + voyant 8x8).
 */

#include "AfficheurExterne.h"
#include "AfficheurConfig.h"

#include <FastLED.h>
#include <string.h>

#define TAILLE_TEXTE_MAX 24 ///< Taille maximale d'un texte mémorisé ('\0' compris)

/* ------------------------------------------------------------------------- */
/*  Types internes (non exposés aux autres modules)                          */
/* ------------------------------------------------------------------------- */

typedef enum
{
    AFFICHEUR_ETEINT = 0,
    AFFICHEUR_TEXTE,
    AFFICHEUR_TEMPS
} ModeAfficheur_t;

typedef struct
{
    ModeAfficheur_t mode;
    char texte[TAILLE_TEXTE_MAX];
    uint32_t tempsCentiemes;
    Couleur_t couleur;
} ContenuAfficheur_t;

typedef enum
{
    VOYANT_ETEINT = 0,
    VOYANT_FIXE,
    VOYANT_CLIGNOTANT
} ModeVoyant_t;

typedef struct
{
    ModeVoyant_t mode;
    Couleur_t couleur;
    uint16_t periodeClignotementMs;
} EtatVoyant_t;

typedef struct
{
    ContenuAfficheur_t contenu;
    uint32_t debutContenuMs;
    int16_t positionTexteAffichee;
    EtatVoyant_t voyant;
    uint32_t debutVoyantMs;
    bool voyantAllume;
    uint8_t luminositeAfficheur;
    uint8_t luminositeVoyant;
} EtatAffichage_t;

/* ------------------------------------------------------------------------- */
/*  Ressources RTOS privées                                                  */
/* ------------------------------------------------------------------------- */

static QueueHandle_t boiteAfficheur = NULL;
static QueueHandle_t boiteVoyant = NULL;
static QueueHandle_t boiteLuminositeAfficheur = NULL;
static QueueHandle_t boiteLuminositeVoyant = NULL;
static TaskHandle_t handleTacheAfficheur = NULL;

/* ------------------------------------------------------------------------- */
/*  Fonctions utilitaires internes                                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Dépose une consigne dans une boîte aux lettres et réveille la tâche d'affichage.
 *
 * @param boite : File FreeRTOS de longueur 1
 * @param consigne : Pointeur vers la consigne à copier
 * @return true si déposée, false si tâche non démarrée ou pointeur NULL
 */
static bool deposerConsigne(QueueHandle_t boite, const void *consigne)
{
    if ((boite == NULL) || (handleTacheAfficheur == NULL) || (consigne == NULL))
    {
        return false;
    }
    // La file de longueur 1 conserve uniquement la consigne la plus récente.
    // xQueueOverwrite remplace toujours la consigne précédente sans jamais bloquer l'appelant
    xQueueOverwrite(boite, consigne);
    // Réveille immédiatement la tâche d’affichage, sans attendre sa temporisation.
    // Réveille immédiatement la tâche d'affichage si elle était en attente
    xTaskNotifyGive(handleTacheAfficheur);
    return true;
}

/**
 * @brief Prépare la chaîne à dessiner sur l'afficheur 8x40 selon le mode courant.
 *
 * @param contenu : Consigne de l'afficheur
 * @param tampon : Tampon de travail de TAILLE_TEXTE_MAX octets
 * @return const char* : Chaîne à dessiner (vide si éteint)
 */
static const char *preparerTexte(const ContenuAfficheur_t *contenu, char *tampon)
{
    if (contenu->mode == AFFICHEUR_TEMPS)
    {
        if (!formaterTemps(contenu->tempsCentiemes, tampon, TAILLE_TEXTE_MAX))
        {
            tampon[0] = '\0';
        }
        return tampon;
    }
    if (contenu->mode == AFFICHEUR_TEXTE)
    {
        return contenu->texte;
    }
    return "";
}

/**
 * @brief Calcule l'abscisse horizontale du texte (centré, ou défilant si > 40 px).
 *
 * @param texte : Chaîne à afficher
 * @param ecouleMs : Temps écoulé depuis la réception de la consigne
 * @return int16_t : Position horizontale en colonnes
 */
static int16_t calculerPositionTexte(const char *texte, uint32_t ecouleMs)
{
    uint16_t largeurTexte = calculerLargeurTexte(texte);
    if (largeurTexte <= AFFICHEUR_LARGEUR)
    {
        // Applique le décalage horizontal (3 colonnes vers la gauche) pour éviter la coupure à droite
        return (int16_t)(calculerPositionCentree(largeurTexte, AFFICHEUR_LARGEUR) + AFFICHEUR_DECALAGE_X);
    }
    return (int16_t)(calculerPositionDefilement(largeurTexte, AFFICHEUR_LARGEUR,
                                                ecouleMs / PERIODE_DEFILEMENT_MS) +
                     AFFICHEUR_DECALAGE_X);
}

/**
 * @brief Indique si une animation périodique est active (défilement texte ou voyant clignotant).
 *
 * @param etat : État courant de l'affichage
 * @return true si la tâche doit se réveiller périodiquement
 */
static bool animationEnCours(const EtatAffichage_t *etat)
{
    char tampon[TAILLE_TEXTE_MAX];

    if (etat->voyant.mode == VOYANT_CLIGNOTANT)
    {
        return true;
    }
    if (etat->contenu.mode == AFFICHEUR_TEXTE)
    {
        return calculerLargeurTexte(preparerTexte(&etat->contenu, tampon)) > AFFICHEUR_LARGEUR;
    }
    return false;
}

/**
 * @brief Envoie un tampon FastLED à son contrôleur avec limitation optionnelle de puissance.
 * @details Utilise showLeds() sur le contrôleur dédié pour ne pas perturber d'autres LED
 *          gérées par FastLED ailleurs dans le projet (ex. barre de LED interne du M5Stack).
 *
 * @param controleur : Contrôleur FastLED cible
 * @param leds : Tampon de LED
 * @param nbLed : Nombre de LED
 * @param luminosite : Luminosité demandée (0..255)
 * @param courantMaxMa : Limite de courant en mA (0 = aucune limite logicielle)
 */
static void envoyerTrameLed(CLEDController *controleur, CRGB *leds, uint16_t nbLed,
                            uint8_t luminosite, uint32_t courantMaxMa)
{
    uint8_t luminositeAppliquee = luminosite;
    if (courantMaxMa > 0)
    {
        // Réduit si nécessaire la luminosité pour respecter la limite de courant configurée.
        luminositeAppliquee = calculate_max_brightness_for_power_mW(
            leds, nbLed, luminosite, (uint32_t)TENSION_ALIMENTATION_V * courantMaxMa);
    }
    // Envoie la trame uniquement sur ce contrôleur (sans affecter l'autre matrice ni GPIO25)
    controleur->showLeds(luminositeAppliquee);
}

/**
 * @brief Lit toutes les boîtes aux lettres et met à jour l'état courant.
 *
 * @param etat : État courant à mettre à jour
 * @param maintenantMs : Date courante en ms
 * @param afficheurModifie : [sortie] mis à true si l'afficheur 8x40 doit être rafraîchi
 * @param voyantModifie : [sortie] mis à true si le voyant 8x8 doit être rafraîchi
 */
static void lireConsignes(EtatAffichage_t *etat, uint32_t maintenantMs,
                          bool *afficheurModifie, bool *voyantModifie)
{
    uint8_t luminosite;

    // Lecture non bloquante de chaque boîte aux lettres (timeout = 0)
    if (xQueueReceive(boiteAfficheur, &etat->contenu, 0) == pdTRUE)
    {
        etat->debutContenuMs = maintenantMs; // Mémorise l'instant de départ pour le défilement
        *afficheurModifie = true;
    }
    if (xQueueReceive(boiteVoyant, &etat->voyant, 0) == pdTRUE)
    {
        etat->debutVoyantMs = maintenantMs; // Mémorise l'instant de départ pour le clignotement
        *voyantModifie = true;
    }
    if (xQueueReceive(boiteLuminositeAfficheur, &luminosite, 0) == pdTRUE)
    {
        etat->luminositeAfficheur = luminosite;
        *afficheurModifie = true;
    }
    if (xQueueReceive(boiteLuminositeVoyant, &luminosite, 0) == pdTRUE)
    {
        etat->luminositeVoyant = luminosite;
        *voyantModifie = true;
    }
}

/**
 * @brief Prépare la tranche LED de la matrice d'affichage 8x40 (index 64..383).
 *
 * @param image : Image logique de l'afficheur
 * @param ledsTranche : Pointeur vers le début de la tranche 8x40 dans le tampon global
 * @param contenu : Consigne courante
 * @param texte : Chaîne préparée
 * @param positionTexte : Abscisse du texte
 * @param luminosite : Luminosité propre à l'afficheur (0..255)
 */
static void preparerTrancheAfficheur(ImageMatrice_t *image, CRGB *ledsTranche,
                                     const ContenuAfficheur_t *contenu, const char *texte,
                                     int16_t positionTexte, uint8_t luminosite)
{
    // Efface le tampon logique puis dessine le texte/chrono si l'afficheur n'est pas éteint
    effacerImage(image);
    if (contenu->mode != AFFICHEUR_ETEINT)
    {
        dessinerTexte(image, texte, positionTexte, TEXTE_LIGNE_HAUT, contenu->couleur);
    }
    // Copie les pixels logiques dans la tranche 8x40 et applique sa luminosité dédiée
    for (uint16_t i = 0; i < AFFICHEUR_NB_LED; i++)
    {
        ledsTranche[i] = CRGB(image->pixels[i].rouge, image->pixels[i].vert, image->pixels[i].bleu);
        ledsTranche[i].nscale8_video(luminosite);
    }
}

/**
 * @brief Prépare la tranche LED du voyant 8x8 (index 0..63) avec une couleur unie (ou éteint).
 *
 * @param ledsTranche : Pointeur vers le début de la tranche 8x8 dans le tampon global
 * @param couleur : Couleur à appliquer
 * @param luminosite : Luminosité propre au voyant (0..255)
 */
static void preparerTrancheVoyant(CRGB *ledsTranche, Couleur_t couleur, uint8_t luminosite)
{
    // Remplit les 64 LED du voyant 8x8 d'une couleur unie puis applique sa luminosité dédiée
    CRGB couleurScalee(couleur.rouge, couleur.vert, couleur.bleu);
    couleurScalee.nscale8_video(luminosite);
    fill_solid(ledsTranche, VOYANT_NB_LED, couleurScalee);
}

/* ------------------------------------------------------------------------- */
/*  Tâche FreeRTOS                                                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Tâche FreeRTOS pilotant l'afficheur 8x40 et le voyant 8x8.
 *
 * @param pvParameters : Non utilisé
 */
static void tacheAfficheurExterne(void *pvParameters)
{
    (void)pvParameters;

    static const ConfigMatrice_t CONFIG_AFFICHEUR = {
        AFFICHEUR_LARGEUR, AFFICHEUR_HAUTEUR, AFFICHEUR_CABLAGE_PAR_COLONNE,
        AFFICHEUR_SERPENTIN, AFFICHEUR_ORIGINE_DROITE, AFFICHEUR_ORIGINE_BAS};
    static Couleur_t pixelsAfficheur[AFFICHEUR_NB_LED];
    // Tampon unique de 384 LED sur GPIO32 : [0..63] = Voyant 8x8, [64..383] = Afficheur 8x40
    static CRGB leds[TOTAL_NB_LED];

    ImageMatrice_t imageAfficheur = {&CONFIG_AFFICHEUR, pixelsAfficheur, AFFICHEUR_NB_LED};

    // Contrôleur FastLED unique sur GPIO32 pilotant la chaîne série 8x8 -> 8x40
    CLEDController *controleur =
        &FastLED.addLeds<WS2812B, BROCHE_LED_MATRIX, GRB>(leds, TOTAL_NB_LED);

    // Initialisation de l'état : les deux matrices démarrent éteintes avec la luminosité par défaut
    uint8_t luminositeInitiale = convertirPourcentageLuminosite(LUMINOSITE_PAR_DEFAUT_PCT);
    EtatAffichage_t etat;
    memset(&etat, 0, sizeof(etat));
    etat.contenu.mode = AFFICHEUR_ETEINT;
    etat.voyant.mode = VOYANT_ETEINT;
    etat.luminositeAfficheur = luminositeInitiale;
    etat.luminositeVoyant = luminositeInitiale;

    bool afficheurModifie = true;
    bool voyantModifie = true;
    TickType_t attente = 0;

    for (;;)
    {
        // Attend une nouvelle consigne ou, en présence d’une animation, le prochain cycle.
        // Dort jusqu'à la prochaine notification (ou reprend immédiatement si animation en cours)
        ulTaskNotifyTake(pdTRUE, attente);

        // Une seule référence temporelle est utilisée pour calculer les animations du cycle.
        uint32_t maintenantMs = millis();
        lireConsignes(&etat, maintenantMs, &afficheurModifie, &voyantModifie);

        // Indique si au moins une des deux tranches (8x8 ou 8x40) doit être renvoyée sur GPIO32
        bool trameModifiee = false;

        // --- Matrice 8x40 (tranche 64..383) : affichage (chrono, textes) ---
        char tampon[TAILLE_TEXTE_MAX];
        const char *texte = preparerTexte(&etat.contenu, tampon);
        int16_t positionTexte = (etat.contenu.mode == AFFICHEUR_ETEINT)
                                    ? 0
                                    : calculerPositionTexte(texte, maintenantMs - etat.debutContenuMs);

        // Met à jour la tranche 8x40 uniquement si sa consigne, sa luminosité ou sa position a changé
        if (afficheurModifie || (positionTexte != etat.positionTexteAffichee))
        {
            preparerTrancheAfficheur(&imageAfficheur, &leds[AFFICHEUR_DEBUT_LED],
                                     &etat.contenu, texte, positionTexte, etat.luminositeAfficheur);
            etat.positionTexteAffichee = positionTexte;
            trameModifiee = true;
        }

        // --- Matrice 8x8 (tranche 0..63) : voyant ---
        bool voyantAllume = (etat.voyant.mode == VOYANT_FIXE) ||
                            ((etat.voyant.mode == VOYANT_CLIGNOTANT) &&
                             calculerPhaseClignotement(maintenantMs - etat.debutVoyantMs,
                                                       etat.voyant.periodeClignotementMs));
        // Met à jour la tranche 8x8 uniquement si sa consigne, sa luminosité ou son état allumé/éteint change
        if (voyantModifie || (voyantAllume != etat.voyantAllume))
        {
            preparerTrancheVoyant(&leds[VOYANT_DEBUT_LED],
                                  voyantAllume ? etat.voyant.couleur : COULEUR_NOIR,
                                  etat.luminositeVoyant);
            etat.voyantAllume = voyantAllume;
            trameModifiee = true;
        }

        // Envoie la trame complète (384 LED) sur GPIO32 si l'une des deux matrices a changé
        if (trameModifiee)
        {
            envoyerTrameLed(controleur, leds, TOTAL_NB_LED, LUMINOSITE_VALEUR_MAX, COURANT_MAX_TOTAL_MA);
        }

        afficheurModifie = false;
        voyantModifie = false;

        // Cadence maximale de rafraîchissement (50 Hz) puis mise en sommeil si aucune animation
        vTaskDelay(pdMS_TO_TICKS(PERIODE_RAFRAICHISSEMENT_MIN_MS));
        attente = animationEnCours(&etat) ? 0 : portMAX_DELAY;
    }
}

/* ------------------------------------------------------------------------- */
/*  API publique                                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Crée les boîtes aux lettres FreeRTOS et lance la tâche d'affichage externe.
 *
 * @return true si démarrée avec succès, false en cas d'échec d'allocation
 */
bool demarrerAfficheurExterne(void)
{
    if (handleTacheAfficheur != NULL)
    {
        return true;
    }

    // Files de longueur 1 : une nouvelle consigne remplace l’ancienne si elle n’a pas encore été traitée.
    // Files de taille 1 utilisées comme boîtes aux lettres (écrites via xQueueOverwrite)
    boiteAfficheur = xQueueCreate(1, sizeof(ContenuAfficheur_t));
    boiteVoyant = xQueueCreate(1, sizeof(EtatVoyant_t));
    boiteLuminositeAfficheur = xQueueCreate(1, sizeof(uint8_t));
    boiteLuminositeVoyant = xQueueCreate(1, sizeof(uint8_t));

    BaseType_t resultat = pdFAIL;
    if ((boiteAfficheur != NULL) && (boiteVoyant != NULL) &&
        (boiteLuminositeAfficheur != NULL) && (boiteLuminositeVoyant != NULL))
    {
        resultat = xTaskCreatePinnedToCore(tacheAfficheurExterne, TACHE_AFFICHEUR_NOM, TACHE_AFFICHEUR_PILE,
                                           NULL, TACHE_AFFICHEUR_PRIORITE, &handleTacheAfficheur,
                                           TACHE_AFFICHEUR_COEUR);
    }

    // En cas d’échec partiel, libère toutes les ressources déjà créées.
    if (resultat != pdPASS)
    {
        if (boiteAfficheur != NULL) vQueueDelete(boiteAfficheur);
        if (boiteVoyant != NULL) vQueueDelete(boiteVoyant);
        if (boiteLuminositeAfficheur != NULL) vQueueDelete(boiteLuminositeAfficheur);
        if (boiteLuminositeVoyant != NULL) vQueueDelete(boiteLuminositeVoyant);
        boiteAfficheur = NULL;
        boiteVoyant = NULL;
        boiteLuminositeAfficheur = NULL;
        boiteLuminositeVoyant = NULL;
        handleTacheAfficheur = NULL;
        return false;
    }
    return true;
}

/**
 * @brief Envoie un temps (en centièmes de seconde) à afficher sur la matrice 8x40.
 *
 * @param centiemes : Temps en centièmes de seconde
 * @param couleur : Couleur d'affichage
 * @return true si la consigne a été déposée
 */
bool afficherTempsExterne(uint32_t centiemes, Couleur_t couleur)
{
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_TEMPS;
    contenu.tempsCentiemes = centiemes;
    contenu.couleur = couleur;
    return deposerConsigne(boiteAfficheur, &contenu);
}

/**
 * @brief Envoie un texte à afficher sur la matrice 8x40 (centré ou défilant).
 *
 * @param texte : Chaîne terminée par '\0'
 * @param couleur : Couleur du texte
 * @return true si la consigne a été déposée
 */
bool afficherTexteExterne(const char *texte, Couleur_t couleur)
{
    if (texte == NULL)
    {
        return false;
    }
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_TEXTE;
    strncpy(contenu.texte, texte, TAILLE_TEXTE_MAX - 1);
    contenu.texte[TAILLE_TEXTE_MAX - 1] = '\0';
    contenu.couleur = couleur;
    return deposerConsigne(boiteAfficheur, &contenu);
}

/**
 * @brief Éteint la matrice 8x40 sans modifier le voyant 8x8.
 *
 * @return true si la consigne a été déposée
 */
bool eteindreAfficheurExterne(void)
{
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_ETEINT;
    return deposerConsigne(boiteAfficheur, &contenu);
}

/**
 * @brief Allume le voyant 8x8 en continu avec la couleur demandée.
 *
 * @param couleur : Couleur unie du voyant
 * @return true si la consigne a été déposée
 */
bool allumerVoyantExterne(Couleur_t couleur)
{
    EtatVoyant_t etat = {VOYANT_FIXE, couleur, 0};
    return deposerConsigne(boiteVoyant, &etat);
}

/**
 * @brief Fait clignoter le voyant 8x8 à la période demandée.
 *
 * @param couleur : Couleur du clignotement
 * @param periodeMs : Période complète en ms (0 = fixe)
 * @return true si la consigne a été déposée
 */
bool faireClignoterVoyantExterne(Couleur_t couleur, uint16_t periodeMs)
{
    EtatVoyant_t etat = {VOYANT_CLIGNOTANT, couleur, periodeMs};
    return deposerConsigne(boiteVoyant, &etat);
}

/**
 * @brief Éteint le voyant 8x8 sans modifier l'afficheur 8x40.
 *
 * @return true si la consigne a été déposée
 */
bool eteindreVoyantExterne(void)
{
    EtatVoyant_t etat = {VOYANT_ETEINT, COULEUR_NOIR, 0};
    return deposerConsigne(boiteVoyant, &etat);
}

/**
 * @brief Règle uniquement la luminosité de la matrice 8x40.
 *
 * @param pourcentage : Luminosité (0..100 %)
 * @return true si la consigne a été déposée
 */
bool reglerLuminositeAfficheur(uint8_t pourcentage)
{
    uint8_t valeur = convertirPourcentageLuminosite(pourcentage);
    return deposerConsigne(boiteLuminositeAfficheur, &valeur);
}

/**
 * @brief Règle uniquement la luminosité du voyant 8x8.
 *
 * @param pourcentage : Luminosité (0..100 %)
 * @return true si la consigne a été déposée
 */
bool reglerLuminositeVoyant(uint8_t pourcentage)
{
    uint8_t valeur = convertirPourcentageLuminosite(pourcentage);
    return deposerConsigne(boiteLuminositeVoyant, &valeur);
}

/**
 * @brief Règle simultanément la luminosité de l'afficheur 8x40 et du voyant 8x8.
 *
 * @param pourcentage : Luminosité (0..100 %)
 * @return true si les deux consignes ont été déposées
 */
bool reglerLuminositeExterne(uint8_t pourcentage)
{
    bool okAfficheur = reglerLuminositeAfficheur(pourcentage);
    bool okVoyant = reglerLuminositeVoyant(pourcentage);
    return okAfficheur && okVoyant;
}
