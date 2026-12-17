/**
 * @file main.cpp
 * @brief Programme de test minimal du module AfficheurExterne (matrice 8x40 + voyant 8x8).
 * @details Ce fichier sert uniquement à tester les deux matrices de manière autonome.
 *          Lors de l'intégration avec les autres binômes, seul le dossier lib/ est à intégrer ;
 *          il suffit d'inclure "AfficheurExterne.h", d'appeler demarrerAfficheurExterne() dans
 *          setup(), puis d'appeler les fonctions d'affichage depuis la tâche de gestion de course.
 *
 *          Commandes sur le M5Stack Core2 :
 *            - Bouton A : étape de course suivante
 *            - Bouton B : diminuer la luminosité (-10 %)
 *            - Bouton C : augmenter la luminosité (+10 %)
 */

#include <M5Unified.h>
#include "AfficheurConfig.h"
#include "AfficheurExterne.h"

/* ------------------------------------------------------------------------- */
/*  Constantes                                                               */
/* ------------------------------------------------------------------------- */

#define VITESSE_SERIE 115200
#define PERIODE_BOUCLE_TEST_MS 20
#define MS_PAR_CENTIEME 10 // Conversion : 1 centième de seconde = 10 ms
#define PAS_LUMINOSITE_PCT 10
#define PERIODE_CLIGNOTEMENT_READY_MS 1000
#define PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS 400
#define TEMPS_EXEMPLE_SECOND_CENTIEMES 712

#define TACHE_TEST_PILE 4096
#define TACHE_TEST_PRIORITE 1
#define COEUR_APPLICATION 1

#define TAILLE_TEXTE_ECRAN 2
#define MARGE_ECRAN 10
#define MARGE_BAS_ECRAN 28

/* ------------------------------------------------------------------------- */
/*  Types                                                                    */
/* ------------------------------------------------------------------------- */

typedef enum
{
    ETAPE_ATTENTE_ABSENT = 0,
    ETAPE_ATTENTE_PRESENT,
    ETAPE_READY,
    ETAPE_COURSE,
    ETAPE_ARRIVEE_PREMIER,
    ETAPE_ARRIVEE_SECOND,
    ETAPE_FAUX_DEPART,
    NB_ETAPES
} EtapeTest_t;

/* ------------------------------------------------------------------------- */
/*  Fonctions de test                                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Retourne le nom lisible d'une étape de test.
 *
 * @param etape : Étape courante
 * @return const char* : Libellé
 */
static const char *obtenirNomEtape(EtapeTest_t etape)
{
    switch (etape)
    {
    case ETAPE_ATTENTE_ABSENT: return "ATTENTE (absent)";
    case ETAPE_ATTENTE_PRESENT: return "ATTENTE (present)";
    case ETAPE_READY: return "READY";
    case ETAPE_COURSE: return "COURSE (chrono)";
    case ETAPE_ARRIVEE_PREMIER: return "ARRIVEE (1er)";
    case ETAPE_ARRIVEE_SECOND: return "ARRIVEE (2nd)";
    case ETAPE_FAUX_DEPART: return "FAUX DEPART";
    default: return "?";
    }
}

/**
 * @brief Affiche l'étape courante et la luminosité sur l'écran du M5Stack.
 *
 * @param etape : Étape courante
 * @param luminositePct : Luminosité actuelle en %
 */
static void afficherEcranTest(EtapeTest_t etape, uint8_t luminositePct)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextSize(TAILLE_TEXTE_ECRAN);
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setCursor(MARGE_ECRAN, MARGE_ECRAN);
    M5.Display.println("Test Afficheur");
    M5.Display.println();
    M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
    M5.Display.printf(" %d/%d %s\n", (int)etape + 1, NB_ETAPES, obtenirNomEtape(etape));
    M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
    M5.Display.printf(" Luminosite : %u %%\n", luminositePct);
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setCursor(MARGE_ECRAN, M5.Display.height() - MARGE_BAS_ECRAN);
    M5.Display.print("Suivant   Lum-    Lum+");
}

/**
 * @brief Envoie au module AfficheurExterne les consignes correspondant à une étape.
 *
 * @param etape : Étape à appliquer
 * @param tempsCourse : Dernier temps mesuré (en centièmes de seconde)
 */
static void appliquerEtape(EtapeTest_t etape, uint32_t tempsCourse)
{
    switch (etape)
    {
    case ETAPE_ATTENTE_ABSENT:
        // Attente grimpeur absent : chrono "0.00" bleu sur 8x40, voyant 8x8 rouge fixe
        afficherTempsExterne(0, COULEUR_BLEU);
        allumerVoyantExterne(COULEUR_ROUGE);
        break;
    case ETAPE_ATTENTE_PRESENT:
        // Attente / prêt grimpeur présent : chrono "0.00" bleu sur 8x40, voyant 8x8 orange fixe
        afficherTempsExterne(0, COULEUR_BLEU);
        allumerVoyantExterne(COULEUR_ORANGE);
        break;
    case ETAPE_READY:
        // Compte à rebours : "READY" vert sur 8x40, voyant 8x8 vert clignotant
        afficherTexteExterne("READY", COULEUR_VERT);
        faireClignoterVoyantExterne(COULEUR_VERT, PERIODE_CLIGNOTEMENT_READY_MS);
        break;
    case ETAPE_COURSE:
        // Course en cours : chrono défilant en bleu sur 8x40, voyant 8x8 éteint
        afficherTempsExterne(0, COULEUR_BLEU);
        eteindreVoyantExterne();
        break;
    case ETAPE_ARRIVEE_PREMIER:
        // Arrivée 1er : temps figé vert sur 8x40, voyant 8x8 vert fixe
        afficherTempsExterne(tempsCourse, COULEUR_VERT);
        allumerVoyantExterne(COULEUR_VERT);
        break;
    case ETAPE_ARRIVEE_SECOND:
        // Arrivée 2nd : temps figé rouge sur 8x40, voyant 8x8 rouge fixe
        afficherTempsExterne(tempsCourse + TEMPS_EXEMPLE_SECOND_CENTIEMES, COULEUR_ROUGE);
        allumerVoyantExterne(COULEUR_ROUGE);
        break;
    case ETAPE_FAUX_DEPART:
    default:
        // Faux départ (fautif) : "FAUX DEPART" rouge défilant sur 8x40, voyant 8x8 rouge clignotant
        afficherTexteExterne("FAUX DEPART", COULEUR_ROUGE);
        faireClignoterVoyantExterne(COULEUR_ROUGE, PERIODE_CLIGNOTEMENT_FAUX_DEPART_MS);
        break;
    }
}

/**
 * @brief Tâche FreeRTOS de test autonome : gère les boutons et appelle l'API AfficheurExterne.
 *
 * @param pvParameters : Non utilisé
 */
static void tacheTestAfficheur(void *pvParameters)
{
    (void)pvParameters;

    EtapeTest_t etape = ETAPE_ATTENTE_ABSENT;
    uint8_t luminositePct = LUMINOSITE_PAR_DEFAUT_PCT;
    uint32_t debutCourseMs = 0;
    uint32_t tempsCourse = 0;

    // Applique l'étape initiale avant d'entrer dans la boucle de test
    appliquerEtape(etape, tempsCourse);
    afficherEcranTest(etape, luminositePct);

    for (;;)
    {
        // Met à jour l’état des boutons tactiles avant de tester les événements.
        // Met à jour l'état des boutons tactiles A, B et C du M5Stack Core2
        M5.update();

        // Bouton A : passe à l'étape suivante du scénario de course
        if (M5.BtnA.wasPressed())
        {
            // Parcourt les états de démonstration puis revient au premier état.
            etape = (EtapeTest_t)((etape + 1) % NB_ETAPES);
            // Pendant la course, met à jour le chronomètre au 1/100e de seconde
        if (etape == ETAPE_COURSE)
            {
                debutCourseMs = millis(); // Mémorise le top départ pour le chrono
                tempsCourse = 0;
            }
            // Applique l'étape initiale avant d'entrer dans la boucle de test
    appliquerEtape(etape, tempsCourse);
            afficherEcranTest(etape, luminositePct);
        }

        // Bouton B : diminue la luminosité des deux matrices par pas de 10 % (plancher à 0 %)
        if (M5.BtnB.wasPressed())
        {
            luminositePct = (luminositePct > PAS_LUMINOSITE_PCT) ? (luminositePct - PAS_LUMINOSITE_PCT) : 0;
            reglerLuminositeExterne(luminositePct);
            afficherEcranTest(etape, luminositePct);
        }

        // Bouton C : augmente la luminosité des deux matrices par pas de 10 % (plafond à 100 %)
        if (M5.BtnC.wasPressed())
        {
            luminositePct = (luminositePct + PAS_LUMINOSITE_PCT <= LUMINOSITE_POURCENT_MAX)
                                ? (luminositePct + PAS_LUMINOSITE_PCT)
                                : LUMINOSITE_POURCENT_MAX;
            reglerLuminositeExterne(luminositePct);
            afficherEcranTest(etape, luminositePct);
        }

        // Pendant la course, met à jour le chronomètre au 1/100e de seconde
        if (etape == ETAPE_COURSE)
        {
            // millis() fournit des millisecondes ; division par 10 pour obtenir des centièmes.
            tempsCourse = (millis() - debutCourseMs) / MS_PAR_CENTIEME;
            afficherTempsExterne(tempsCourse, COULEUR_BLEU);
        }

        vTaskDelay(pdMS_TO_TICKS(PERIODE_BOUCLE_TEST_MS));
    }
}

/* ------------------------------------------------------------------------- */
/*  Arduino                                                                  */
/* ------------------------------------------------------------------------- */

/** @brief Initialise le M5Stack, le port série et le module d’affichage externe.
 * @details Lance ensuite la tâche FreeRTOS qui simule les étapes de course.
 */
/**
 * @brief Point d'entrée Arduino : initialise le M5Stack, le module d'affichage et la tâche de test.
 */
void setup()
{
    M5.begin(); // Initialise les périphériques du M5Stack, dont l’écran et les boutons.
    Serial.begin(VITESSE_SERIE); // Active les messages de diagnostic sur le port série.

    // Le module externe démarre sa propre tâche ; il doit être initialisé avant le scénario de test.
    // Démarre la tâche FreeRTOS dédiée aux matrices 8x40 et 8x8
    if (!demarrerAfficheurExterne())
    {
        M5.Display.setTextColor(TFT_RED);
        M5.Display.println("ERREUR : demarrage afficheur");
        Serial.println("[ERREUR] Impossible de demarrer la tache d'affichage externe");
        return;
    }

    // Isole le scénario de test dans une tâche FreeRTOS dédiée.
    // Crée la tâche de test autonome sur le cœur applicatif (cœur 1)
    if (xTaskCreatePinnedToCore(tacheTestAfficheur, "TestAfficheur", TACHE_TEST_PILE,
                                NULL, TACHE_TEST_PRIORITE, NULL, COEUR_APPLICATION) != pdPASS)
    {
        Serial.println("[ERREUR] Creation de la tache de test impossible");
    }
}

/** @brief Supprime la tâche Arduino loop : le programme fonctionne avec les tâches FreeRTOS.
 */
/**
 * @brief Boucle Arduino inutilisée : tout le traitement est assuré par les tâches FreeRTOS.
 */
void loop()
{
    // Supprime la tâche loopTask pour libérer ses ressources
    vTaskDelete(NULL);
}
