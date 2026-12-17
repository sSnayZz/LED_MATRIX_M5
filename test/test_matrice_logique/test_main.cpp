/**
 * @file test_main.cpp
 * @brief Tests unitaires (Unity) du module MatriceLogique, exécutés sur PC.
 * @details Lancement : pio test -e native
 *          Couvre les cas nominaux, les cas limites et les cas d'erreur de chaque fonction.
 */

#include <unity.h>
#include <string.h>
#include "MatriceLogique.h"

/* Configurations de référence */
static const ConfigMatrice_t CONFIG_AFFICHEUR = {40, 8, true, true, false, false};  // colonnes zigzag
static const ConfigMatrice_t CONFIG_LIGNES = {8, 8, false, false, false, false};    // lignes progressives
static const ConfigMatrice_t CONFIG_LIGNES_ZIGZAG = {8, 8, false, true, false, false};

static Couleur_t pixels[40 * 8];
static ImageMatrice_t image = {&CONFIG_AFFICHEUR, pixels, 40 * 8};

/** @brief Réinitialise le tampon partagé avant chaque test unitaire. */
void setUp(void)
{
    image.config = &CONFIG_AFFICHEUR;
    image.pixels = pixels;
    image.nbPixels = 40 * 8;
    effacerImage(&image);
}

/** @brief Aucun nettoyage supplémentaire n’est nécessaire après les tests. */
void tearDown(void) {}

/** @brief Compte les pixels allumés de l'image de test. */
static uint16_t compterPixelsAllumes(void)
{
    uint16_t nb = 0;
    for (uint16_t i = 0; i < image.nbPixels; i++)
    {
        if (!couleursEgales(pixels[i], COULEUR_NOIR))
        {
            nb++;
        }
    }
    return nb;
}

/* ----------------------------- Couleurs --------------------------------- */

/** @brief Compare deux couleurs RVB. */
void test_couleurs_egales(void)
{
    TEST_ASSERT_TRUE(couleursEgales(COULEUR_ROUGE, COULEUR_ROUGE));
    TEST_ASSERT_FALSE(couleursEgales(COULEUR_ROUGE, COULEUR_ORANGE));
}

/* ----------------------------- Mapping ---------------------------------- */

/** @brief Vérifie le mapping d’une matrice câblée par colonnes en zigzag. */
void test_index_colonnes_zigzag(void)
{
    TEST_ASSERT_EQUAL_INT32(0, calculerIndexLed(&CONFIG_AFFICHEUR, 0, 0));
    TEST_ASSERT_EQUAL_INT32(7, calculerIndexLed(&CONFIG_AFFICHEUR, 0, 7));
    TEST_ASSERT_EQUAL_INT32(15, calculerIndexLed(&CONFIG_AFFICHEUR, 1, 0)); // colonne impaire inversée
    TEST_ASSERT_EQUAL_INT32(8, calculerIndexLed(&CONFIG_AFFICHEUR, 1, 7));
    TEST_ASSERT_EQUAL_INT32(16, calculerIndexLed(&CONFIG_AFFICHEUR, 2, 0));
    TEST_ASSERT_EQUAL_INT32(312, calculerIndexLed(&CONFIG_AFFICHEUR, 39, 7)); // dernière colonne (impaire)
    TEST_ASSERT_EQUAL_INT32(319, calculerIndexLed(&CONFIG_AFFICHEUR, 39, 0));
}

/** @brief Vérifie le mapping par lignes, avec et sans serpentin. */
void test_index_lignes(void)
{
    TEST_ASSERT_EQUAL_INT32(0, calculerIndexLed(&CONFIG_LIGNES, 0, 0));
    TEST_ASSERT_EQUAL_INT32(9, calculerIndexLed(&CONFIG_LIGNES, 1, 1));
    TEST_ASSERT_EQUAL_INT32(14, calculerIndexLed(&CONFIG_LIGNES_ZIGZAG, 1, 1));
    TEST_ASSERT_EQUAL_INT32(63, calculerIndexLed(&CONFIG_LIGNES, 7, 7));
}

/** @brief Vérifie les origines physiques droite et bas. */
void test_index_origines_inversees(void)
{
    ConfigMatrice_t config = CONFIG_AFFICHEUR;
    config.origineDroite = true;
    config.origineBas = true;
    TEST_ASSERT_EQUAL_INT32(0, calculerIndexLed(&config, 39, 7));
    TEST_ASSERT_EQUAL_INT32(319, calculerIndexLed(&config, 0, 7));
}

/** @brief Vérifie que chaque pixel logique correspond à un index physique unique. */
void test_index_bijectif(void)
{
    // Chaque LED doit correspondre à exactement un pixel
    static bool utilise[320];
    memset(utilise, 0, sizeof(utilise));
    for (int16_t x = 0; x < 40; x++)
    {
        for (int16_t y = 0; y < 8; y++)
        {
            int32_t index = calculerIndexLed(&CONFIG_AFFICHEUR, x, y);
            TEST_ASSERT_TRUE(index >= 0 && index < 320);
            TEST_ASSERT_FALSE(utilise[index]);
            utilise[index] = true;
        }
    }
}

/** @brief Vérifie le rejet des coordonnées hors limites et d’une configuration NULL. */
void test_index_hors_matrice_et_null(void)
{
    TEST_ASSERT_EQUAL_INT32(-1, calculerIndexLed(&CONFIG_AFFICHEUR, -1, 0));
    TEST_ASSERT_EQUAL_INT32(-1, calculerIndexLed(&CONFIG_AFFICHEUR, 0, -1));
    TEST_ASSERT_EQUAL_INT32(-1, calculerIndexLed(&CONFIG_AFFICHEUR, 40, 0));
    TEST_ASSERT_EQUAL_INT32(-1, calculerIndexLed(&CONFIG_AFFICHEUR, 0, 8));
    TEST_ASSERT_EQUAL_INT32(-1, calculerIndexLed(NULL, 0, 0));
}

/* ------------------------------ Image ----------------------------------- */

/** @brief Vérifie le comportement des fonctions avec un tampon invalide. */
void test_image_invalide(void)
{
    ImageMatrice_t mauvaise = {&CONFIG_AFFICHEUR, NULL, 320};
    TEST_ASSERT_FALSE(imageValide(NULL));
    TEST_ASSERT_FALSE(imageValide(&mauvaise));
    mauvaise.pixels = pixels;
    mauvaise.nbPixels = 100; // tampon trop petit
    TEST_ASSERT_FALSE(imageValide(&mauvaise));
    TEST_ASSERT_FALSE(effacerImage(&mauvaise));
    TEST_ASSERT_FALSE(allumerPixel(&mauvaise, 0, 0, COULEUR_ROUGE));
    TEST_ASSERT_FALSE(dessinerTexte(&mauvaise, "A", 0, 0, COULEUR_ROUGE));
}

/** @brief Vérifie l’allumage de pixels puis l’effacement complet. */
void test_effacer_image(void)
{
    TEST_ASSERT_TRUE(allumerPixel(&image, 0, 0, COULEUR_VERT));
    TEST_ASSERT_TRUE(allumerPixel(&image, 39, 7, COULEUR_BLEU));
    TEST_ASSERT_EQUAL_UINT16(2, compterPixelsAllumes());
    TEST_ASSERT_TRUE(effacerImage(&image));
    TEST_ASSERT_EQUAL_UINT16(0, compterPixelsAllumes());
}

/** @brief Vérifie l’écriture à la bonne position et le rejet hors matrice. */
void test_allumer_pixel(void)
{
    TEST_ASSERT_TRUE(allumerPixel(&image, 1, 0, COULEUR_BLEU));
    TEST_ASSERT_TRUE(couleursEgales(COULEUR_BLEU, pixels[15]));
    TEST_ASSERT_FALSE(allumerPixel(&image, 40, 0, COULEUR_BLEU)); // découpage
    TEST_ASSERT_EQUAL_UINT16(1, compterPixelsAllumes());
}

/* ------------------------------ Police ---------------------------------- */

/** @brief Vérifie la recherche des glyphes et la gestion des caractères non supportés. */
void test_glyphes(void)
{
    TEST_ASSERT_EQUAL_CHAR('A', obtenirGlyphe('A')->caractere);
    TEST_ASSERT_EQUAL_CHAR('A', obtenirGlyphe('a')->caractere); // minuscule -> majuscule
    TEST_ASSERT_EQUAL_CHAR('?', obtenirGlyphe('#')->caractere); // non supporté
    TEST_ASSERT_EQUAL_UINT8(5, obtenirGlyphe('0')->largeur);
    TEST_ASSERT_EQUAL_UINT8(5, obtenirGlyphe('1')->largeur);   // chiffres à chasse fixe
    TEST_ASSERT_EQUAL_UINT8(2, obtenirGlyphe('.')->largeur);
}

/** @brief Vérifie le calcul de la largeur de différents textes. */
void test_largeur_texte(void)
{
    TEST_ASSERT_EQUAL_UINT16(0, calculerLargeurTexte(NULL));
    TEST_ASSERT_EQUAL_UINT16(0, calculerLargeurTexte(""));
    TEST_ASSERT_EQUAL_UINT16(5, calculerLargeurTexte("8"));
    TEST_ASSERT_EQUAL_UINT16(20, calculerLargeurTexte("0.00"));  // 5+1+2+1+5+1+5
    TEST_ASSERT_EQUAL_UINT16(29, calculerLargeurTexte("READY"));
    TEST_ASSERT_EQUAL_UINT16(32, calculerLargeurTexte("999.99")); // tient sur 40 colonnes
    TEST_ASSERT_TRUE(calculerLargeurTexte("FAUX DEPART") > 40);  // doit défiler
}

/** @brief Vérifie le rendu bitmap d’un caractère. */
void test_dessiner_texte(void)
{
    TEST_ASSERT_FALSE(dessinerTexte(&image, NULL, 0, 0, COULEUR_ROUGE));
    TEST_ASSERT_TRUE(dessinerTexte(&image, "I", 0, 0, COULEUR_ROUGE));
    // 'I' = 0x41, 0x7F, 0x41 -> 2 + 7 + 2 pixels
    TEST_ASSERT_EQUAL_UINT16(11, compterPixelsAllumes());
    TEST_ASSERT_TRUE(couleursEgales(COULEUR_ROUGE, pixels[calculerIndexLed(&CONFIG_AFFICHEUR, 1, 3)]));
}

/** @brief Vérifie le dessin partiel sans débordement mémoire. */
void test_dessiner_texte_decoupe(void)
{
    // Texte partiellement hors matrice : pas de débordement mémoire, seuls les pixels visibles
    TEST_ASSERT_TRUE(dessinerTexte(&image, "I", -2, 0, COULEUR_ROUGE));
    TEST_ASSERT_EQUAL_UINT16(2, compterPixelsAllumes()); // seule la 3e colonne (0x41) est visible
    effacerImage(&image);
    TEST_ASSERT_TRUE(dessinerTexte(&image, "FAUX DEPART", 38, 0, COULEUR_ROUGE));
    TEST_ASSERT_TRUE(compterPixelsAllumes() > 0);
}

/** @brief Vérifie le calcul du centrage horizontal. */
void test_position_centree(void)
{
    TEST_ASSERT_EQUAL_INT16(10, calculerPositionCentree(20, 40));
    TEST_ASSERT_EQUAL_INT16(0, calculerPositionCentree(40, 40));
    TEST_ASSERT_EQUAL_INT16(-5, calculerPositionCentree(50, 40));
}

/** @brief Vérifie les positions du texte défilant et le retour cyclique. */
void test_position_defilement(void)
{
    TEST_ASSERT_EQUAL_INT16(40, calculerPositionDefilement(60, 40, 0));   // entre par la droite
    TEST_ASSERT_EQUAL_INT16(0, calculerPositionDefilement(60, 40, 40));
    TEST_ASSERT_EQUAL_INT16(-59, calculerPositionDefilement(60, 40, 99)); // dernière colonne visible
    TEST_ASSERT_EQUAL_INT16(40, calculerPositionDefilement(60, 40, 100)); // cycle suivant
    TEST_ASSERT_EQUAL_INT16(0, calculerPositionDefilement(0, 0, 5));      // cas dégénéré
}

/* ------------------------------ Temps ----------------------------------- */

/** @brief Vérifie le formatage secondes/centièmes. */
void test_formater_temps(void)
{
    char tampon[TAILLE_TEXTE_TEMPS];
    TEST_ASSERT_TRUE(formaterTemps(0, tampon, sizeof(tampon)));
    TEST_ASSERT_EQUAL_STRING("0.00", tampon);
    TEST_ASSERT_TRUE(formaterTemps(5, tampon, sizeof(tampon)));
    TEST_ASSERT_EQUAL_STRING("0.05", tampon);
    TEST_ASSERT_TRUE(formaterTemps(734, tampon, sizeof(tampon)));
    TEST_ASSERT_EQUAL_STRING("7.34", tampon);
    TEST_ASSERT_TRUE(formaterTemps(5000, tampon, sizeof(tampon))); // timeout max 50 s
    TEST_ASSERT_EQUAL_STRING("50.00", tampon);
    TEST_ASSERT_TRUE(formaterTemps(99999, tampon, sizeof(tampon)));
    TEST_ASSERT_EQUAL_STRING("999.99", tampon);
}

/** @brief Vérifie la saturation et le rejet des tampons invalides. */
void test_formater_temps_saturation_et_erreurs(void)
{
    char tampon[TAILLE_TEXTE_TEMPS];
    char petit[4];
    TEST_ASSERT_TRUE(formaterTemps(0xFFFFFFFFUL, tampon, sizeof(tampon)));
    TEST_ASSERT_EQUAL_STRING("999.99", tampon);
    TEST_ASSERT_FALSE(formaterTemps(0, NULL, 10));
    TEST_ASSERT_FALSE(formaterTemps(0, petit, sizeof(petit)));
}

/** @brief Vérifie les phases allumée et éteinte du clignotement. */
void test_phase_clignotement(void)
{
    TEST_ASSERT_TRUE(calculerPhaseClignotement(123, 0)); // pas de clignotement
    TEST_ASSERT_TRUE(calculerPhaseClignotement(0, 400));
    TEST_ASSERT_TRUE(calculerPhaseClignotement(199, 400));
    TEST_ASSERT_FALSE(calculerPhaseClignotement(200, 400));
    TEST_ASSERT_FALSE(calculerPhaseClignotement(399, 400));
    TEST_ASSERT_TRUE(calculerPhaseClignotement(400, 400));
}

/* ---------------------------- Luminosité -------------------------------- */

/** @brief Vérifie la conversion de luminosité vers l’échelle FastLED. */
void test_convertir_pourcentage_luminosite(void)
{
    TEST_ASSERT_EQUAL_UINT8(0, convertirPourcentageLuminosite(0));
    TEST_ASSERT_EQUAL_UINT8(51, convertirPourcentageLuminosite(20));
    TEST_ASSERT_EQUAL_UINT8(128, convertirPourcentageLuminosite(50));
    TEST_ASSERT_EQUAL_UINT8(255, convertirPourcentageLuminosite(100));
    TEST_ASSERT_EQUAL_UINT8(255, convertirPourcentageLuminosite(150)); // saturation
    TEST_ASSERT_EQUAL_UINT8(255, convertirPourcentageLuminosite(255));
}

/** @brief Enregistre puis exécute les tests unitaires avec Unity. */
int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_couleurs_egales);
    RUN_TEST(test_index_colonnes_zigzag);
    RUN_TEST(test_index_lignes);
    RUN_TEST(test_index_origines_inversees);
    RUN_TEST(test_index_bijectif);
    RUN_TEST(test_index_hors_matrice_et_null);
    RUN_TEST(test_image_invalide);
    RUN_TEST(test_effacer_image);
    RUN_TEST(test_allumer_pixel);
    RUN_TEST(test_glyphes);
    RUN_TEST(test_largeur_texte);
    RUN_TEST(test_dessiner_texte);
    RUN_TEST(test_dessiner_texte_decoupe);
    RUN_TEST(test_position_centree);
    RUN_TEST(test_position_defilement);
    RUN_TEST(test_formater_temps);
    RUN_TEST(test_formater_temps_saturation_et_erreurs);
    RUN_TEST(test_phase_clignotement);
    RUN_TEST(test_convertir_pourcentage_luminosite);
    return UNITY_END();
}
