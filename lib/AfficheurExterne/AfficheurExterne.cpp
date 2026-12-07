/**
 * @file AfficheurExterne.cpp
 * @brief Implémentation de la tâche FreeRTOS d'affichage externe (afficheur 8x40 + voyant 8x8).
 */

#include "AfficheurExterne.h"
#include "AfficheurConfig.h"

#include <FastLED.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/*  Ressources RTOS du module (privées : jamais accessibles hors de ce fichier) */
/* ------------------------------------------------------------------------- */

static QueueHandle_t boiteAfficheur = NULL;  ///< Boîte aux lettres (file de 1) : ContenuAfficheur_t
static QueueHandle_t boiteVoyant = NULL;     ///< Boîte aux lettres (file de 1) : EtatVoyant_t
static QueueHandle_t boiteLuminosite = NULL; ///< Boîte aux lettres (file de 1) : uint8_t
static TaskHandle_t handleTacheAfficheur = NULL;

/* ------------------------------------------------------------------------- */
/*  Types internes à la tâche                                                */
/* ------------------------------------------------------------------------- */

/**
 * @brief Résumé de ce qui est visible sur l'afficheur à un instant donné.
 * @details Permet de ne renvoyer une trame aux LED que si l'image a réellement changé.
 */
typedef struct
{
    bool allume;           ///< Phase de clignotement (texte visible ou non)
    int16_t positionTexte; ///< Abscisse du texte (change lors d'un défilement)
    uint16_t indexMire;    ///< LED active de la mire de test
} CleAfficheur_t;

/**
 * @brief État courant mémorisé par la tâche d'affichage.
 */
typedef struct
{
    ContenuAfficheur_t contenu; ///< Dernière consigne de l'afficheur
    uint32_t debutContenuMs;    ///< Date de réception de la consigne (référence des animations)
    CleAfficheur_t cleAffichee; ///< Image actuellement visible sur l'afficheur
    EtatVoyant_t voyant;        ///< Dernière consigne du voyant
    uint32_t debutVoyantMs;     ///< Date de réception de la consigne voyant
    bool voyantAllume;          ///< Phase actuellement visible sur le voyant
    uint8_t luminosite;         ///< Luminosité demandée
} EtatAffichage_t;

/* ------------------------------------------------------------------------- */
/*  Fonctions utilitaires                                                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Dépose une consigne dans une boîte aux lettres et réveille la tâche d'affichage.
 *
 * @param boite : File de longueur 1 cible
 * @param consigne : Pointeur vers la consigne à copier
 * @return true si la consigne a été déposée, false si tâche non démarrée ou pointeur NULL
 */
static bool deposerConsigne(QueueHandle_t boite, const void *consigne)
{
    if ((boite == NULL) || (handleTacheAfficheur == NULL) || (consigne == NULL))
    {
        return false;
    }
    xQueueOverwrite(boite, consigne); // Ne bloque jamais : écrase l'ancienne consigne
    xTaskNotifyGive(handleTacheAfficheur);
    return true;
}

/**
 * @brief Copie un texte de façon sûre dans une consigne (troncature + '\0' garanti).
 *
 * @param destination : Tampon de TAILLE_TEXTE_MAX octets
 * @param source : Texte source (non NULL)
 */
static void copierTexte(char *destination, const char *source)
{
    strncpy(destination, source, TAILLE_TEXTE_MAX - 1);
    destination[TAILLE_TEXTE_MAX - 1] = '\0';
}

/**
 * @brief Prépare le texte à afficher selon le mode (texte libre ou temps formaté).
 *
 * @param contenu : Consigne courante
 * @param tampon : Tampon de travail de TAILLE_TEXTE_MAX octets
 * @return const char* : Texte à afficher (chaîne vide si rien à afficher)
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
 * @brief Calcule ce qui doit être visible sur l'afficheur à l'instant courant.
 *
 * @param contenu : Consigne courante
 * @param ecouleMs : Temps écoulé depuis la réception de la consigne
 * @return CleAfficheur_t : Résumé de l'image à afficher
 */
static CleAfficheur_t calculerCleAfficheur(const ContenuAfficheur_t *contenu, uint32_t ecouleMs)
{
    CleAfficheur_t cle = {false, 0, 0};
    char tampon[TAILLE_TEXTE_MAX];

    switch (contenu->mode)
    {
    case AFFICHEUR_MIRE:
        cle.allume = true;
        cle.indexMire = (uint16_t)((ecouleMs / PERIODE_MIRE_MS) % AFFICHEUR_NB_LED);
        break;

    case AFFICHEUR_TEXTE:
    case AFFICHEUR_TEMPS:
    {
        cle.allume = calculerPhaseClignotement(ecouleMs, contenu->periodeClignotementMs);
        uint16_t largeurTexte = calculerLargeurTexte(preparerTexte(contenu, tampon));
        if (largeurTexte <= AFFICHEUR_LARGEUR)
        {
            cle.positionTexte = calculerPositionCentree(largeurTexte, AFFICHEUR_LARGEUR);
        }
        else
        {
            cle.positionTexte = calculerPositionDefilement(largeurTexte, AFFICHEUR_LARGEUR,
                                                           ecouleMs / PERIODE_DEFILEMENT_MS);
        }
        break;
    }

    case AFFICHEUR_ETEINT:
    default:
        break;
    }
    return cle;
}

/**
 * @brief Compare deux résumés d'image de l'afficheur.
 *
 * @param a : Premier résumé
 * @param b : Second résumé
 * @return true si les deux images sont identiques
 */
static bool clesEgales(const CleAfficheur_t *a, const CleAfficheur_t *b)
{
    return (a->allume == b->allume) && (a->positionTexte == b->positionTexte) && (a->indexMire == b->indexMire);
}

/**
 * @brief Indique si l'afficheur ou le voyant nécessitent un rafraîchissement périodique.
 *
 * @param etat : État courant
 * @return true si une animation (clignotement, défilement, mire) est en cours
 */
static bool animationEnCours(const EtatAffichage_t *etat)
{
    const ContenuAfficheur_t *c = &etat->contenu;
    char tampon[TAILLE_TEXTE_MAX];

    if (etat->voyant.mode == VOYANT_CLIGNOTANT)
    {
        return true;
    }
    if (c->mode == AFFICHEUR_MIRE)
    {
        return true;
    }
    if ((c->mode == AFFICHEUR_TEXTE) || (c->mode == AFFICHEUR_TEMPS))
    {
        return (c->periodeClignotementMs > 0) ||
               (calculerLargeurTexte(preparerTexte(c, tampon)) > AFFICHEUR_LARGEUR);
    }
    return false;
}

/* ------------------------------------------------------------------------- */
/*  Rendu                                                                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Dessine l'image de l'afficheur dans le tampon de pixels.
 *
 * @param image : Image de l'afficheur
 * @param contenu : Consigne courante
 * @param cle : Résumé de l'image à produire
 */
static void dessinerAfficheur(ImageMatrice_t *image, const ContenuAfficheur_t *contenu, const CleAfficheur_t *cle)
{
    char tampon[TAILLE_TEXTE_MAX];

    effacerImage(image);
    if (!cle->allume)
    {
        return;
    }
    if (contenu->mode == AFFICHEUR_MIRE)
    {
        // Indices physiques (pas de conversion x,y) : on visualise l'ordre réel de la chaîne
        image->pixels[cle->indexMire] = COULEUR_VERT;
        image->pixels[0] = COULEUR_ROUGE;
        return;
    }
    dessinerTexte(image, preparerTexte(contenu, tampon), cle->positionTexte, TEXTE_LIGNE_HAUT, contenu->couleur);
}

/**
 * @brief Copie un tampon de pixels vers le tampon FastLED et l'envoie aux LED.
 * @details Utilise showLeds() du contrôleur (et non FastLED.show()) afin de ne rafraîchir
 *          que la matrice concernée, sans toucher aux autres LED gérées par FastLED
 *          (ex. barre de LED interne du M5Stack pilotée par une autre tâche).
 *
 * @param controleur : Contrôleur FastLED de la matrice
 * @param pixels : Tampon source
 * @param leds : Tampon FastLED
 * @param nbLed : Nombre de LED
 * @param luminosite : Luminosité demandée
 * @param courantMaxMa : Budget de courant de la matrice
 */
static void envoyerAuxLed(CLEDController *controleur, const Couleur_t *pixels, CRGB *leds, uint16_t nbLed,
                          uint8_t luminosite, uint32_t courantMaxMa)
{
    for (uint16_t i = 0; i < nbLed; i++)
    {
        leds[i] = CRGB(pixels[i].rouge, pixels[i].vert, pixels[i].bleu);
    }
    uint8_t luminositeLimitee = calculate_max_brightness_for_power_mW(
        leds, nbLed, luminosite, (uint32_t)TENSION_ALIMENTATION_V * courantMaxMa);
    controleur->showLeds(luminositeLimitee);
}

/**
 * @brief Lit les boîtes aux lettres et met à jour l'état courant.
 *
 * @param etat : État courant à mettre à jour
 * @param maintenantMs : Date courante en ms
 * @param afficheurModifie : [sortie] true si une nouvelle consigne afficheur a été reçue
 * @param voyantModifie : [sortie] true si une nouvelle consigne voyant a été reçue
 */
static void lireConsignes(EtatAffichage_t *etat, uint32_t maintenantMs, bool *afficheurModifie, bool *voyantModifie)
{
    uint8_t luminosite;

    if (xQueueReceive(boiteAfficheur, &etat->contenu, 0) == pdTRUE)
    {
        etat->debutContenuMs = maintenantMs;
        *afficheurModifie = true;
    }
    if (xQueueReceive(boiteVoyant, &etat->voyant, 0) == pdTRUE)
    {
        etat->debutVoyantMs = maintenantMs;
        *voyantModifie = true;
    }
    if (xQueueReceive(boiteLuminosite, &luminosite, 0) == pdTRUE)
    {
        etat->luminosite = luminosite;
        *afficheurModifie = true;
        *voyantModifie = true;
    }
}

/* ------------------------------------------------------------------------- */
/*  Tâche                                                                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Tâche FreeRTOS d'affichage externe.
 * @details Dort jusqu'à réception d'une notification (nouvelle consigne) ou, si une
 *          animation est en cours, se réveille périodiquement. Une trame n'est envoyée
 *          à une matrice que si son image a changé, et au plus toutes les
 *          PERIODE_RAFRAICHISSEMENT_MIN_MS.
 *
 * @param pvParameters : Non utilisé
 */
static void tacheAfficheurExterne(void *pvParameters)
{
    (void)pvParameters;

    // Tampons possédés exclusivement par cette tâche
    static const ConfigMatrice_t CONFIG_AFFICHEUR = {
        AFFICHEUR_LARGEUR, AFFICHEUR_HAUTEUR, AFFICHEUR_CABLAGE_PAR_COLONNE,
        AFFICHEUR_SERPENTIN, AFFICHEUR_ORIGINE_DROITE, AFFICHEUR_ORIGINE_BAS};
    static const ConfigMatrice_t CONFIG_VOYANT = {
        VOYANT_LARGEUR, VOYANT_HAUTEUR, VOYANT_CABLAGE_PAR_COLONNE,
        VOYANT_SERPENTIN, VOYANT_ORIGINE_DROITE, VOYANT_ORIGINE_BAS};
    static Couleur_t pixelsAfficheur[AFFICHEUR_NB_LED];
    static Couleur_t pixelsVoyant[VOYANT_NB_LED];
    static CRGB ledsAfficheur[AFFICHEUR_NB_LED];
    static CRGB ledsVoyant[VOYANT_NB_LED];

    ImageMatrice_t imageAfficheur = {&CONFIG_AFFICHEUR, pixelsAfficheur, AFFICHEUR_NB_LED};
    ImageMatrice_t imageVoyant = {&CONFIG_VOYANT, pixelsVoyant, VOYANT_NB_LED};

    CLEDController *controleurAfficheur =
        &FastLED.addLeds<WS2812B, BROCHE_AFFICHEUR, GRB>(ledsAfficheur, AFFICHEUR_NB_LED);
    CLEDController *controleurVoyant =
        &FastLED.addLeds<WS2812B, BROCHE_VOYANT, GRB>(ledsVoyant, VOYANT_NB_LED);

    EtatAffichage_t etat;
    memset(&etat, 0, sizeof(etat));
    etat.contenu.mode = AFFICHEUR_ETEINT;
    etat.voyant.mode = VOYANT_ETEINT;
    etat.luminosite = LUMINOSITE_PAR_DEFAUT;

    // Premier passage : on force l'extinction des deux matrices
    bool afficheurModifie = true;
    bool voyantModifie = true;
    TickType_t attente = 0;

    for (;;)
    {
        // Attente d'une nouvelle consigne (ou du prochain pas d'animation)
        ulTaskNotifyTake(pdTRUE, attente);

        uint32_t maintenantMs = millis();
        lireConsignes(&etat, maintenantMs, &afficheurModifie, &voyantModifie);

        // --- Afficheur 8x40 ---
        CleAfficheur_t cle = calculerCleAfficheur(&etat.contenu, maintenantMs - etat.debutContenuMs);
        if (afficheurModifie || !clesEgales(&cle, &etat.cleAffichee))
        {
            dessinerAfficheur(&imageAfficheur, &etat.contenu, &cle);
            envoyerAuxLed(controleurAfficheur, pixelsAfficheur, ledsAfficheur, AFFICHEUR_NB_LED,
                          etat.luminosite, COURANT_MAX_AFFICHEUR_MA);
            etat.cleAffichee = cle;
        }

        // --- Voyant 8x8 ---
        bool voyantAllume = (etat.voyant.mode == VOYANT_FIXE) ||
                            ((etat.voyant.mode == VOYANT_CLIGNOTANT) &&
                             calculerPhaseClignotement(maintenantMs - etat.debutVoyantMs,
                                                       etat.voyant.periodeClignotementMs));
        if (voyantModifie || (voyantAllume != etat.voyantAllume))
        {
            remplirImage(&imageVoyant, voyantAllume ? etat.voyant.couleur : COULEUR_NOIR);
            envoyerAuxLed(controleurVoyant, pixelsVoyant, ledsVoyant, VOYANT_NB_LED,
                          etat.luminosite, COURANT_MAX_VOYANT_MA);
            etat.voyantAllume = voyantAllume;
        }

        afficheurModifie = false;
        voyantModifie = false;

        // Limitation du débit de trames ; les notifications reçues entre-temps sont mémorisées
        vTaskDelay(pdMS_TO_TICKS(PERIODE_RAFRAICHISSEMENT_MIN_MS));
        attente = animationEnCours(&etat) ? 0 : portMAX_DELAY;
    }
}

/* ------------------------------------------------------------------------- */
/*  API publique                                                             */
/* ------------------------------------------------------------------------- */

bool demarrerAfficheurExterne(void)
{
    if (handleTacheAfficheur != NULL)
    {
        return true; // Déjà démarrée
    }

    boiteAfficheur = xQueueCreate(1, sizeof(ContenuAfficheur_t));
    boiteVoyant = xQueueCreate(1, sizeof(EtatVoyant_t));
    boiteLuminosite = xQueueCreate(1, sizeof(uint8_t));

    BaseType_t resultat = pdFAIL;
    if ((boiteAfficheur != NULL) && (boiteVoyant != NULL) && (boiteLuminosite != NULL))
    {
        resultat = xTaskCreatePinnedToCore(tacheAfficheurExterne, TACHE_AFFICHEUR_NOM, TACHE_AFFICHEUR_PILE,
                                           NULL, TACHE_AFFICHEUR_PRIORITE, &handleTacheAfficheur,
                                           TACHE_AFFICHEUR_COEUR);
    }

    if (resultat != pdPASS)
    {
        // Libération des ressources partiellement allouées
        if (boiteAfficheur != NULL) vQueueDelete(boiteAfficheur);
        if (boiteVoyant != NULL) vQueueDelete(boiteVoyant);
        if (boiteLuminosite != NULL) vQueueDelete(boiteLuminosite);
        boiteAfficheur = NULL;
        boiteVoyant = NULL;
        boiteLuminosite = NULL;
        handleTacheAfficheur = NULL;
        return false;
    }
    return true;
}

bool afficheurExterneEstDemarre(void)
{
    return handleTacheAfficheur != NULL;
}

bool envoyerContenuAfficheur(const ContenuAfficheur_t *contenu)
{
    return deposerConsigne(boiteAfficheur, contenu);
}

bool afficherTempsExterne(uint32_t centiemes, Couleur_t couleur)
{
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_TEMPS;
    contenu.tempsCentiemes = centiemes;
    contenu.couleur = couleur;
    return envoyerContenuAfficheur(&contenu);
}

bool afficherTexteClignotantExterne(const char *texte, Couleur_t couleur, uint16_t periodeMs)
{
    if (texte == NULL)
    {
        return false;
    }
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_TEXTE;
    copierTexte(contenu.texte, texte);
    contenu.couleur = couleur;
    contenu.periodeClignotementMs = periodeMs;
    return envoyerContenuAfficheur(&contenu);
}

bool afficherTexteExterne(const char *texte, Couleur_t couleur)
{
    return afficherTexteClignotantExterne(texte, couleur, 0);
}

bool eteindreAfficheurExterne(void)
{
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_ETEINT;
    return envoyerContenuAfficheur(&contenu);
}

bool afficherMireExterne(void)
{
    ContenuAfficheur_t contenu = {};
    contenu.mode = AFFICHEUR_MIRE;
    return envoyerContenuAfficheur(&contenu);
}

bool envoyerEtatVoyant(const EtatVoyant_t *etat)
{
    return deposerConsigne(boiteVoyant, etat);
}

bool allumerVoyantExterne(Couleur_t couleur)
{
    EtatVoyant_t etat = {VOYANT_FIXE, couleur, 0};
    return envoyerEtatVoyant(&etat);
}

bool faireClignoterVoyantExterne(Couleur_t couleur, uint16_t periodeMs)
{
    EtatVoyant_t etat = {VOYANT_CLIGNOTANT, couleur, periodeMs};
    return envoyerEtatVoyant(&etat);
}

bool eteindreVoyantExterne(void)
{
    EtatVoyant_t etat = {VOYANT_ETEINT, COULEUR_NOIR, 0};
    return envoyerEtatVoyant(&etat);
}

bool reglerLuminositeExterne(uint8_t luminosite)
{
    return deposerConsigne(boiteLuminosite, &luminosite);
}
