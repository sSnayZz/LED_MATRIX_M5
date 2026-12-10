/**
 * @file MatriceLogique.h
 * @brief Logique pure (indépendante du matériel) de rendu sur matrices de LED adressables.
 * @details Ce module ne dépend ni d'Arduino, ni de FastLED, ni de FreeRTOS : il peut donc
 *          être testé unitairement sur PC (environnement PlatformIO « native »).
 *          Il fournit :
 *            - la conversion coordonnées (x, y) -> index de LED (câblage serpentin ou non),
 *            - une police bitmap 5x7 et le dessin de texte,
 *            - le formatage des temps au 1/100e de seconde,
 *            - les calculs de clignotement, de défilement et de luminosité.
 *
 *          Repère utilisé : x = 0 colonne de gauche, y = 0 ligne du haut
 *          (vu de face, côté LED).
 */

#pragma once

#include <stdint.h>
#include <stddef.h>

/* ------------------------------------------------------------------------- */
/*  Couleurs                                                                 */
/* ------------------------------------------------------------------------- */

/**
 * @brief Couleur RVB sur 24 bits (même agencement mémoire que CRGB de FastLED).
 */
typedef struct
{
    uint8_t rouge; ///< Composante rouge (0..255)
    uint8_t vert;  ///< Composante verte (0..255)
    uint8_t bleu;  ///< Composante bleue (0..255)
} Couleur_t;

/// Couleurs normalisées du cahier des charges
static const Couleur_t COULEUR_NOIR = {0, 0, 0};
static const Couleur_t COULEUR_ROUGE = {255, 0, 0};
static const Couleur_t COULEUR_VERT = {0, 255, 0};
static const Couleur_t COULEUR_BLEU = {0, 0, 255};
static const Couleur_t COULEUR_ORANGE = {255, 80, 0}; ///< Vert réduit : rendu « orange » réaliste sur WS2812B
static const Couleur_t COULEUR_BLANC = {255, 255, 255};

/**
 * @brief Compare deux couleurs.
 *
 * @param a : Première couleur
 * @param b : Seconde couleur
 * @return true si les trois composantes sont identiques
 */
bool couleursEgales(Couleur_t a, Couleur_t b);

/* ------------------------------------------------------------------------- */
/*  Géométrie / câblage de la matrice                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Description physique du câblage d'une matrice de LED.
 */
typedef struct
{
    uint16_t largeur;       ///< Nombre de colonnes (ex. 40)
    uint16_t hauteur;       ///< Nombre de lignes (ex. 8)
    bool cablageParColonne; ///< true : les LED consécutives se suivent verticalement (cas des dalles souples 8xN)
    bool serpentin;         ///< true : le sens s'inverse à chaque colonne (ou ligne) - « zigzag »
    bool origineDroite;     ///< true : la LED n°0 est sur la colonne de droite
    bool origineBas;        ///< true : la LED n°0 est sur la ligne du bas
} ConfigMatrice_t;

/**
 * @brief Calcule l'index de la LED (position dans la chaîne) correspondant à un pixel.
 *
 * @param config : Description du câblage de la matrice (non NULL)
 * @param x : Colonne logique (0 = gauche)
 * @param y : Ligne logique (0 = haut)
 * @return int32_t : Index de la LED dans [0 .. largeur*hauteur-1], ou -1 si pixel hors
 *         matrice ou config NULL
 */
int32_t calculerIndexLed(const ConfigMatrice_t *config, int16_t x, int16_t y);

/* ------------------------------------------------------------------------- */
/*  Image (tampon de pixels indexé dans l'ordre de la chaîne de LED)          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Tampon d'image associé à une matrice.
 * @details Les pixels sont rangés dans l'ordre physique des LED, le tampon peut donc
 *          être copié tel quel vers le pilote de LED.
 */
typedef struct
{
    const ConfigMatrice_t *config; ///< Câblage de la matrice
    Couleur_t *pixels;             ///< Tampon de largeur*hauteur pixels (fourni par l'appelant)
    uint16_t nbPixels;             ///< Taille du tampon en pixels
} ImageMatrice_t;

/**
 * @brief Vérifie qu'une image est utilisable (pointeurs non NULL, tampon assez grand).
 *
 * @param image : Image à vérifier
 * @return true si l'image est valide
 */
bool imageValide(const ImageMatrice_t *image);

/**
 * @brief Éteint tous les pixels de l'image.
 *
 * @param image : Image cible
 * @return true si succès, false si image invalide
 */
bool effacerImage(ImageMatrice_t *image);

/**
 * @brief Allume un pixel. Les pixels hors matrice sont ignorés (découpage pour le défilement).
 *
 * @param image : Image cible
 * @param x : Colonne logique
 * @param y : Ligne logique
 * @param couleur : Couleur du pixel
 * @return true si le pixel a été écrit, false s'il est hors matrice ou image invalide
 */
bool allumerPixel(ImageMatrice_t *image, int16_t x, int16_t y, Couleur_t couleur);

/* ------------------------------------------------------------------------- */
/*  Police 5x7 et texte                                                      */
/* ------------------------------------------------------------------------- */

#define POLICE_HAUTEUR 7          ///< Hauteur des glyphes en pixels
#define POLICE_LARGEUR_MAX 5      ///< Largeur maximale d'un glyphe
#define POLICE_ESPACEMENT 1       ///< Nombre de colonnes vides entre deux caractères

/**
 * @brief Glyphe de la police : colonnes codées sur 8 bits, bit 0 = ligne du haut.
 */
typedef struct
{
    char caractere;                       ///< Caractère ASCII représenté
    uint8_t largeur;                      ///< Largeur utile en colonnes (1..5)
    uint8_t colonnes[POLICE_LARGEUR_MAX]; ///< Bitmap colonne par colonne
} Glyphe_t;

/**
 * @brief Retourne le glyphe d'un caractère (minuscules converties en majuscules).
 *
 * @param caractere : Caractère ASCII
 * @return const Glyphe_t* : Glyphe trouvé, ou glyphe '?' si caractère non supporté
 */
const Glyphe_t *obtenirGlyphe(char caractere);

/**
 * @brief Calcule la largeur en pixels d'un texte (espacement inter-caractères compris).
 *
 * @param texte : Chaîne terminée par '\0'
 * @return uint16_t : Largeur en colonnes (0 si texte NULL ou vide)
 */
uint16_t calculerLargeurTexte(const char *texte);

/**
 * @brief Dessine un texte dans l'image (les parties hors matrice sont découpées).
 *
 * @param image : Image cible
 * @param texte : Chaîne terminée par '\0'
 * @param x : Colonne du coin haut-gauche du texte (peut être négative)
 * @param y : Ligne du coin haut-gauche du texte
 * @param couleur : Couleur du texte
 * @return true si succès, false si image invalide ou texte NULL
 */
bool dessinerTexte(ImageMatrice_t *image, const char *texte, int16_t x, int16_t y, Couleur_t couleur);

/**
 * @brief Calcule l'abscisse permettant de centrer un texte horizontalement.
 *
 * @param largeurTexte : Largeur du texte en colonnes
 * @param largeurMatrice : Largeur de la matrice en colonnes
 * @return int16_t : Abscisse de départ (négative si le texte est plus large que la matrice)
 */
int16_t calculerPositionCentree(uint16_t largeurTexte, uint16_t largeurMatrice);

/**
 * @brief Calcule l'abscisse d'un texte défilant de droite à gauche.
 * @details Le texte entre par la droite et sort complètement par la gauche, puis le cycle
 *          recommence. Durée d'un cycle = largeurMatrice + largeurTexte pas.
 *
 * @param largeurTexte : Largeur du texte en colonnes
 * @param largeurMatrice : Largeur de la matrice en colonnes
 * @param pas : Numéro du pas de défilement (incrémenté régulièrement)
 * @return int16_t : Abscisse de départ du texte
 */
int16_t calculerPositionDefilement(uint16_t largeurTexte, uint16_t largeurMatrice, uint32_t pas);

/* ------------------------------------------------------------------------- */
/*  Temps                                                                    */
/* ------------------------------------------------------------------------- */

#define TEMPS_MAX_CENTIEMES 99999UL ///< 999.99 s : valeur maximale affichable (saturation)
#define TAILLE_TEXTE_TEMPS 8        ///< Taille minimale du tampon pour formaterTemps ("999.99" + '\0')

/**
 * @brief Formate un temps exprimé en centièmes de seconde au format « S.CC ».
 * @details Exemples : 0 -> "0.00", 734 -> "7.34", 12345 -> "123.45".
 *          Au-delà de TEMPS_MAX_CENTIEMES, la valeur est saturée à "999.99".
 *
 * @param centiemes : Temps en centièmes de seconde
 * @param tampon : Tampon de sortie
 * @param taille : Taille du tampon (>= TAILLE_TEXTE_TEMPS)
 * @return true si succès, false si tampon NULL ou trop petit
 */
bool formaterTemps(uint32_t centiemes, char *tampon, size_t taille);

/**
 * @brief Indique si un élément clignotant doit être allumé à un instant donné.
 *
 * @param tempsMs : Temps écoulé depuis le début du clignotement en ms
 * @param periodeMs : Période complète du clignotement en ms (0 = pas de clignotement)
 * @return true pendant la première demi-période (ou toujours si periodeMs == 0)
 */
bool calculerPhaseClignotement(uint32_t tempsMs, uint32_t periodeMs);

/* ------------------------------------------------------------------------- */
/*  Luminosité                                                               */
/* ------------------------------------------------------------------------- */

#define LUMINOSITE_POURCENT_MAX 100U ///< Pourcentage maximal de luminosité
#define LUMINOSITE_VALEUR_MAX 255U   ///< Valeur PWM maximale (FastLED)

/**
 * @brief Convertit une luminosité exprimée en pourcentage (0..100) en valeur 0..255.
 * @details Toute valeur supérieure à 100 est saturée à 100 %.
 *
 * @param pourcentage : Luminosité demandée en % (0..100)
 * @return uint8_t : Luminosité correspondante dans [0..255]
 */
uint8_t convertirPourcentageLuminosite(uint8_t pourcentage);
