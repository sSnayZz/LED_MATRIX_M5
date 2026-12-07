/**
 * @file main.cpp
 * @brief Programme de test autonome de la partie « Étudiant D » (afficheur et voyant LED_MATRIX).
 * @details Ce programme permet de tester la tâche d'affichage externe indépendamment des
 *          autres parties du projet : une tâche « Scénario » simule la tâche « Gestion course »
 *          (étudiant A) et envoie les consignes que celle-ci enverra lors de l'intégration.
 *
 *          Commandes (boutons tactiles du M5Stack Core2) :
 *            - Bouton A : étape suivante du scénario
 *            - Bouton B : déroulement automatique de tout le scénario
 *            - Bouton C : mire de test du câblage
 *          Les mêmes commandes sont disponibles depuis le moniteur série : 'a', 'b', 'c'.
 *
 *          Architecture de test :
 *              tacheBoutons --(file evenementsTest)--> tacheScenario --(API)--> tâche AfficheurExt
 */

#include <M5Unified.h>
#include "AfficheurExterne.h"

/* ------------------------------------------------------------------------- */
/*  Constantes                                                               */
/* ------------------------------------------------------------------------- */

#define VITESSE_SERIE 115200
#define LONGUEUR_FILE_EVENEMENTS 5
#define PERIODE_SCRUTATION_BOUTONS_MS 20
#define PERIODE_ENVOI_CHRONO_MS 10       ///< Le temps est envoyé au 1/100e comme le fera la gestion course
#define DUREE_ETAPE_AUTO_MS 2500         ///< Durée de chaque étape en mode automatique
#define DUREE_MAX_COURSE_MS 8000         ///< Arrivée simulée si aucun appui
#define MS_PAR_CENTIEME 10

#define NB_BIPS 3
#define INTERVALLE_BIPS_MS 1000
#define DUREE_BIP_MS 200
#define FREQUENCE_BIP_GRAVE_HZ 700
#define FREQUENCE_BIP_AIGU_HZ 1500
#define VOLUME_HAUT_PARLEUR 80

#define PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS 400
#define TEMPS_SECOND_GRIMPEUR_CENTIEMES 712 ///< Temps fictif du second grimpeur (7.12 s)

#define TACHE_SCENARIO_PILE 4096
#define TACHE_SCENARIO_PRIORITE 3
#define TACHE_BOUTONS_PILE 4096
#define TACHE_BOUTONS_PRIORITE 1
#define COEUR_APPLICATION 1

#define TAILLE_TEXTE_ECRAN 2
#define MARGE_ECRAN 10
#define MARGE_BAS_ECRAN 28

/* ------------------------------------------------------------------------- */
/*  Types                                                                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Commandes envoyées par la tâche boutons à la tâche scénario.
 */
typedef enum
{
    EVT_ETAPE_SUIVANTE,
    EVT_MODE_AUTO,
    EVT_MIRE
} EvenementTest_t;

/**
 * @brief Étapes du scénario de test (reprend les états de la course).
 */
typedef enum
{
    ETAPE_ATTENTE_ABSENT = 0,
    ETAPE_ATTENTE_PRESENT,
    ETAPE_COMPTE_A_REBOURS,
    ETAPE_COURSE,
    ETAPE_ARRIVEE_PREMIER,
    ETAPE_ARRIVEE_SECOND,
    ETAPE_FAUX_DEPART_FAUTIF,
    ETAPE_FAUX_DEPART_AUTRE,
    ETAPE_ABANDON,
    NB_ETAPES,
    ETAPE_MIRE = NB_ETAPES ///< Étape hors cycle
} EtapeTest_t;

/**
 * @brief Contexte de la tâche scénario (variables locales à la tâche).
 */
typedef struct
{
    EtapeTest_t etape;      ///< Étape courante
    uint32_t debutEtapeMs;  ///< Date d'entrée dans l'étape
    uint32_t tempsCourse;   ///< Dernier temps de course (centièmes)
    uint8_t bipsEmis;       ///< Nombre de bips déjà émis pendant le compte à rebours
    bool voyantBipAllume;   ///< Voyant vert du compte à rebours allumé
    bool modeAuto;          ///< Déroulement automatique en cours
} ContexteScenario_t;

/* ------------------------------------------------------------------------- */
/*  Prototypes                                                               */
/* ------------------------------------------------------------------------- */

void tacheScenario(void *pvParameters);
void tacheBoutons(void *pvParameters);

/* ------------------------------------------------------------------------- */
/*  Écran du M5Stack (utilisé uniquement par la tâche scénario)              */
/* ------------------------------------------------------------------------- */

/**
 * @brief Retourne le libellé d'une étape du scénario.
 *
 * @param etape : Étape
 * @return const char* : Libellé lisible
 */
static const char *obtenirNomEtape(EtapeTest_t etape)
{
    switch (etape)
    {
    case ETAPE_ATTENTE_ABSENT: return "ATTENTE (absent)";
    case ETAPE_ATTENTE_PRESENT: return "ATTENTE (present)";
    case ETAPE_COMPTE_A_REBOURS: return "COMPTE A REBOURS";
    case ETAPE_COURSE: return "COURSE";
    case ETAPE_ARRIVEE_PREMIER: return "ARRIVEE (1er)";
    case ETAPE_ARRIVEE_SECOND: return "ARRIVEE (2nd)";
    case ETAPE_FAUX_DEPART_FAUTIF: return "FAUX DEPART (fautif)";
    case ETAPE_FAUX_DEPART_AUTRE: return "FAUX DEPART (autre)";
    case ETAPE_ABANDON: return "ABANDON / TIMEOUT";
    case ETAPE_MIRE: return "MIRE DE TEST";
    default: return "?";
    }
}

/**
 * @brief Affiche l'étape courante et l'aide sur l'écran du M5Stack.
 *
 * @param contexte : Contexte du scénario
 */
static void afficherEcranTest(const ContexteScenario_t *contexte)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextSize(TAILLE_TEXTE_ECRAN);
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setCursor(MARGE_ECRAN, MARGE_ECRAN);
    M5.Display.println("Test LED_MATRIX");
    M5.Display.println();
    M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
    if (contexte->etape < NB_ETAPES)
    {
        M5.Display.printf(" %d/%d ", (int)contexte->etape + 1, NB_ETAPES);
    }
    M5.Display.printf("%s\n", obtenirNomEtape(contexte->etape));
    M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
    M5.Display.printf(" Auto : %s\n", contexte->modeAuto ? "OUI" : "NON");
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setCursor(MARGE_ECRAN, M5.Display.height() - MARGE_BAS_ECRAN);
    M5.Display.print("Suivant   Auto    Mire");
    Serial.printf("[TEST] Etape : %s\n", obtenirNomEtape(contexte->etape));
}

/* ------------------------------------------------------------------------- */
/*  Scénario : consignes envoyées à la tâche d'affichage externe             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Envoie les consignes correspondant à l'entrée dans une étape.
 *
 * @param contexte : Contexte du scénario (étape déjà mise à jour)
 */
static void entrerDansEtape(ContexteScenario_t *contexte)
{
    contexte->debutEtapeMs = millis();
    contexte->bipsEmis = 0;
    contexte->voyantBipAllume = false;

    switch (contexte->etape)
    {
    case ETAPE_ATTENTE_ABSENT:
        afficherTempsExterne(0, COULEUR_BLEU);
        allumerVoyantExterne(COULEUR_ROUGE);
        break;
    case ETAPE_ATTENTE_PRESENT:
        afficherTempsExterne(0, COULEUR_BLEU);
        allumerVoyantExterne(COULEUR_ORANGE);
        break;
    case ETAPE_COMPTE_A_REBOURS:
        afficherTexteExterne("READY", COULEUR_VERT);
        eteindreVoyantExterne();
        break;
    case ETAPE_COURSE:
        contexte->tempsCourse = 0;
        afficherTempsExterne(0, COULEUR_BLEU);
        eteindreVoyantExterne();
        break;
    case ETAPE_ARRIVEE_PREMIER:
        afficherTempsExterne(contexte->tempsCourse, COULEUR_VERT);
        allumerVoyantExterne(COULEUR_VERT);
        break;
    case ETAPE_ARRIVEE_SECOND:
        afficherTempsExterne(contexte->tempsCourse + TEMPS_SECOND_GRIMPEUR_CENTIEMES, COULEUR_ROUGE);
        allumerVoyantExterne(COULEUR_ROUGE);
        break;
    case ETAPE_FAUX_DEPART_FAUTIF:
        afficherTexteExterne("FAUX DEPART", COULEUR_ROUGE);
        faireClignoterVoyantExterne(COULEUR_ROUGE, PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS);
        break;
    case ETAPE_FAUX_DEPART_AUTRE:
        afficherTexteExterne("FAUX DEPART", COULEUR_VERT);
        faireClignoterVoyantExterne(COULEUR_VERT, PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS);
        break;
    case ETAPE_ABANDON:
        afficherTexteClignotantExterne("ABANDON", COULEUR_ROUGE, PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS);
        allumerVoyantExterne(COULEUR_ROUGE);
        break;
    case ETAPE_MIRE:
    default:
        afficherMireExterne();
        allumerVoyantExterne(COULEUR_BLANC);
        break;
    }
    afficherEcranTest(contexte);
}

/**
 * @brief Passe à l'étape suivante du cycle (la mire revient au début du cycle).
 *
 * @param contexte : Contexte du scénario
 */
static void passerEtapeSuivante(ContexteScenario_t *contexte)
{
    if (contexte->etape >= ETAPE_ABANDON)
    {
        contexte->etape = ETAPE_ATTENTE_ABSENT;
        contexte->modeAuto = false; // Fin du déroulement automatique
    }
    else
    {
        contexte->etape = (EtapeTest_t)(contexte->etape + 1);
    }
    entrerDansEtape(contexte);
}

/**
 * @brief Gère les bips du compte à rebours et le voyant vert synchronisé.
 *
 * @param contexte : Contexte du scénario
 * @param ecouleMs : Temps écoulé depuis le début de l'étape
 * @return true quand le signal de départ est terminé (passage en COURSE)
 */
static bool gererCompteARebours(ContexteScenario_t *contexte, uint32_t ecouleMs)
{
    // Début d'un bip : voyant vert + son (2 graves puis 1 aigu)
    if ((contexte->bipsEmis < NB_BIPS) && (ecouleMs >= (uint32_t)contexte->bipsEmis * INTERVALLE_BIPS_MS))
    {
        bool dernierBip = (contexte->bipsEmis == NB_BIPS - 1);
        M5.Speaker.tone(dernierBip ? FREQUENCE_BIP_AIGU_HZ : FREQUENCE_BIP_GRAVE_HZ, DUREE_BIP_MS);
        allumerVoyantExterne(COULEUR_VERT);
        contexte->voyantBipAllume = true;
        contexte->bipsEmis++;
    }

    // Fin du bip en cours : extinction du voyant
    if (contexte->voyantBipAllume && (contexte->bipsEmis > 0))
    {
        uint32_t finBipMs = (uint32_t)(contexte->bipsEmis - 1) * INTERVALLE_BIPS_MS + DUREE_BIP_MS;
        if (ecouleMs >= finBipMs)
        {
            eteindreVoyantExterne();
            contexte->voyantBipAllume = false;
            return contexte->bipsEmis == NB_BIPS; // Fin du « Starting Beep »
        }
    }
    return false;
}

/**
 * @brief Traitement périodique de l'étape courante (animations pilotées par la gestion course).
 *
 * @param contexte : Contexte du scénario
 */
static void traiterEtapeCourante(ContexteScenario_t *contexte)
{
    uint32_t ecouleMs = millis() - contexte->debutEtapeMs;

    switch (contexte->etape)
    {
    case ETAPE_COMPTE_A_REBOURS:
        if (gererCompteARebours(contexte, ecouleMs))
        {
            passerEtapeSuivante(contexte);
        }
        break;

    case ETAPE_COURSE:
        // Envoi du temps au 1/100e, exactement comme le fera la tâche « Gestion course »
        contexte->tempsCourse = ecouleMs / MS_PAR_CENTIEME;
        afficherTempsExterne(contexte->tempsCourse, COULEUR_BLEU);
        if (ecouleMs >= DUREE_MAX_COURSE_MS)
        {
            passerEtapeSuivante(contexte);
        }
        break;

    default:
        if (contexte->modeAuto && (ecouleMs >= DUREE_ETAPE_AUTO_MS))
        {
            passerEtapeSuivante(contexte);
        }
        break;
    }
}

/**
 * @brief Calcule le délai d'attente maximal de la prochaine commande.
 *
 * @param contexte : Contexte du scénario
 * @return TickType_t : Délai en ticks (portMAX_DELAY si aucune action périodique)
 */
static TickType_t calculerDelaiAttente(const ContexteScenario_t *contexte)
{
    if ((contexte->etape == ETAPE_COMPTE_A_REBOURS) || (contexte->etape == ETAPE_COURSE))
    {
        return pdMS_TO_TICKS(PERIODE_ENVOI_CHRONO_MS);
    }
    if (contexte->modeAuto)
    {
        return pdMS_TO_TICKS(PERIODE_SCRUTATION_BOUTONS_MS);
    }
    return portMAX_DELAY;
}

/* ------------------------------------------------------------------------- */
/*  Tâches                                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Tâche simulant la tâche « Gestion course » : exécute le scénario de test.
 *
 * @param pvParameters : File des événements de test (QueueHandle_t)
 */
void tacheScenario(void *pvParameters)
{
    QueueHandle_t evenementsTest = (QueueHandle_t)pvParameters;
    ContexteScenario_t contexte = {};
    contexte.etape = ETAPE_ATTENTE_ABSENT;
    entrerDansEtape(&contexte);

    for (;;)
    {
        EvenementTest_t evenement;
        if (xQueueReceive(evenementsTest, &evenement, calculerDelaiAttente(&contexte)) == pdTRUE)
        {
            switch (evenement)
            {
            case EVT_ETAPE_SUIVANTE:
                contexte.modeAuto = false;
                passerEtapeSuivante(&contexte);
                break;
            case EVT_MODE_AUTO:
                contexte.modeAuto = true;
                contexte.etape = ETAPE_ATTENTE_ABSENT;
                entrerDansEtape(&contexte);
                break;
            case EVT_MIRE:
                contexte.modeAuto = false;
                contexte.etape = ETAPE_MIRE;
                entrerDansEtape(&contexte);
                break;
            }
        }
        else
        {
            traiterEtapeCourante(&contexte);
        }
    }
}

/**
 * @brief Convertit un caractère reçu sur la liaison série en événement de test.
 *
 * @param caractere : Caractère reçu
 * @param evenement : [sortie] Événement correspondant
 * @return true si le caractère correspond à une commande
 */
static bool convertirCommandeSerie(int caractere, EvenementTest_t *evenement)
{
    switch (caractere)
    {
    case 'a': case 'A': *evenement = EVT_ETAPE_SUIVANTE; return true;
    case 'b': case 'B': *evenement = EVT_MODE_AUTO; return true;
    case 'c': case 'C': *evenement = EVT_MIRE; return true;
    default: return false;
    }
}

/**
 * @brief Tâche de scrutation des boutons tactiles et de la liaison série.
 *
 * @param pvParameters : File des événements de test (QueueHandle_t)
 */
void tacheBoutons(void *pvParameters)
{
    QueueHandle_t evenementsTest = (QueueHandle_t)pvParameters;
    TickType_t dernierReveil = xTaskGetTickCount();

    for (;;)
    {
        EvenementTest_t evenement;
        bool evenementDetecte = false;

        M5.update();
        if (M5.BtnA.wasPressed()) { evenement = EVT_ETAPE_SUIVANTE; evenementDetecte = true; }
        else if (M5.BtnB.wasPressed()) { evenement = EVT_MODE_AUTO; evenementDetecte = true; }
        else if (M5.BtnC.wasPressed()) { evenement = EVT_MIRE; evenementDetecte = true; }
        else if (Serial.available() > 0) { evenementDetecte = convertirCommandeSerie(Serial.read(), &evenement); }

        if (evenementDetecte && (xQueueSend(evenementsTest, &evenement, 0) != pdTRUE))
        {
            Serial.println("[TEST] File d'evenements pleine : commande ignoree");
        }
        vTaskDelayUntil(&dernierReveil, pdMS_TO_TICKS(PERIODE_SCRUTATION_BOUTONS_MS));
    }
}

/* ------------------------------------------------------------------------- */
/*  Arduino                                                                  */
/* ------------------------------------------------------------------------- */

void setup()
{
    M5.begin();
    Serial.begin(VITESSE_SERIE);
    M5.Speaker.setVolume(VOLUME_HAUT_PARLEUR);

    if (!demarrerAfficheurExterne())
    {
        M5.Display.setTextColor(TFT_RED);
        M5.Display.println("ERREUR : demarrage afficheur externe");
        Serial.println("[ERREUR] Impossible de demarrer la tache d'affichage externe");
        return;
    }

    QueueHandle_t evenementsTest = xQueueCreate(LONGUEUR_FILE_EVENEMENTS, sizeof(EvenementTest_t));
    if (evenementsTest == NULL)
    {
        Serial.println("[ERREUR] Creation de la file d'evenements impossible");
        return;
    }

    if ((xTaskCreatePinnedToCore(tacheScenario, "Scenario", TACHE_SCENARIO_PILE, evenementsTest,
                                 TACHE_SCENARIO_PRIORITE, NULL, COEUR_APPLICATION) != pdPASS) ||
        (xTaskCreatePinnedToCore(tacheBoutons, "Boutons", TACHE_BOUTONS_PILE, evenementsTest,
                                 TACHE_BOUTONS_PRIORITE, NULL, COEUR_APPLICATION) != pdPASS))
    {
        Serial.println("[ERREUR] Creation des taches de test impossible");
    }
}

void loop()
{
    // Tout le traitement est réalisé dans les tâches FreeRTOS
    vTaskDelete(NULL);
}
