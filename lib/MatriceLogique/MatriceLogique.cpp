/**
 * @file MatriceLogique.cpp
 * @brief Implémentation de la logique pure de rendu sur matrices de LED.
 */

#include "MatriceLogique.h"

#include <stdio.h>

/* ------------------------------------------------------------------------- */
/*  Police 5x7 (dérivée de la police « glcdfont » classique, bit 0 = haut)    */
/* ------------------------------------------------------------------------- */

/// Table des glyphes supportés. Les chiffres ont tous une largeur de 5 pour que
/// l'affichage d'un chronomètre ne « saute » pas quand les chiffres changent.
static const Glyphe_t POLICE[] = {
    {' ', 3, {0x00, 0x00, 0x00, 0x00, 0x00}},
    {'.', 2, {0x60, 0x60, 0x00, 0x00, 0x00}},
    {':', 2, {0x36, 0x36, 0x00, 0x00, 0x00}},
    {'-', 3, {0x08, 0x08, 0x08, 0x00, 0x00}},
    {'!', 1, {0x5F, 0x00, 0x00, 0x00, 0x00}},
    {'/', 5, {0x20, 0x10, 0x08, 0x04, 0x02}},
    {'?', 5, {0x02, 0x01, 0x51, 0x09, 0x06}},
    {'0', 5, {0x3E, 0x51, 0x49, 0x45, 0x3E}},
    {'1', 5, {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', 5, {0x42, 0x61, 0x51, 0x49, 0x46}},
    {'3', 5, {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', 5, {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {'5', 5, {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', 5, {0x3C, 0x4A, 0x49, 0x49, 0x30}},
    {'7', 5, {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', 5, {0x36, 0x49, 0x49, 0x49, 0x36}},
    {'9', 5, {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {'A', 5, {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'B', 5, {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', 5, {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {'D', 5, {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', 5, {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', 5, {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', 5, {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', 5, {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', 3, {0x41, 0x7F, 0x41, 0x00, 0x00}},
    {'J', 5, {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {'K', 5, {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'L', 5, {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'M', 5, {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {'N', 5, {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', 5, {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {'P', 5, {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'Q', 5, {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {'R', 5, {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'S', 5, {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'T', 5, {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', 5, {0x3F, 0x40, 0x40, 0x40, 0x3F}},
    {'V', 5, {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'W', 5, {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'X', 5, {0x63, 0x14, 0x08, 0x14, 0x63}},
    {'Y', 5, {0x07, 0x08, 0x70, 0x08, 0x07}},
    {'Z', 5, {0x61, 0x51, 0x49, 0x45, 0x43}},
};

#define NB_GLYPHES (sizeof(POLICE) / sizeof(POLICE[0]))
#define CARACTERE_INCONNU '?'
#define CENTIEMES_PAR_SECONDE 100UL

/* ------------------------------------------------------------------------- */
/*  Couleurs                                                                 */
/* ------------------------------------------------------------------------- */

/** @brief Compare les trois composantes RVB de deux couleurs.
 * @param a Première couleur. @param b Seconde couleur.
 * @return true si les trois composantes sont identiques.
 */
/**
 * @brief Compare deux couleurs RVB composante par composante.
 *
 * @param a : Première couleur
 * @param b : Seconde couleur
 * @return true si les trois composantes sont identiques
 */
bool couleursEgales(Couleur_t a, Couleur_t b)
{
    return (a.rouge == b.rouge) && (a.vert == b.vert) && (a.bleu == b.bleu);
}

/* ------------------------------------------------------------------------- */
/*  Géométrie                                                                */
/* ------------------------------------------------------------------------- */

/** @brief Convertit une coordonnée logique en index dans la chaîne physique.
 * @param config Configuration du câblage. @param x Colonne depuis la gauche. @param y Ligne depuis le haut.
 * @return Index de LED, ou -1 si la configuration est NULL ou le pixel hors limites.
 */
/**
 * @brief Convertit des coordonnées logiques (x, y) en index linéaire dans la chaîne de LED.
 *
 * @param config : Configuration physique de la matrice
 * @param x : Colonne logique (0 = gauche)
 * @param y : Ligne logique (0 = haut)
 * @return int32_t : Index de la LED ou -1 si hors matrice / config NULL
 */
int32_t calculerIndexLed(const ConfigMatrice_t *config, int16_t x, int16_t y)
{
    if (config == NULL)
    {
        return -1;
    }
    if ((x < 0) || (y < 0) || (x >= (int16_t)config->largeur) || (y >= (int16_t)config->hauteur))
    {
        return -1;
    }

    // 1. Passage du repère logique (haut-gauche) au repère physique (origine = LED n°0)
    int32_t colonne = config->origineDroite ? (config->largeur - 1 - x) : x;
    int32_t ligne = config->origineBas ? (config->hauteur - 1 - y) : y;

    // 2. Parcours de la chaîne : colonne par colonne ou ligne par ligne
    if (config->cablageParColonne)
    {
        // En serpentin, une colonne sur deux est parcourue en sens inverse
        if (config->serpentin && (colonne % 2 == 1))
        {
            ligne = config->hauteur - 1 - ligne;
        }
        return colonne * config->hauteur + ligne;
    }

    if (config->serpentin && (ligne % 2 == 1))
    {
        colonne = config->largeur - 1 - colonne;
    }
    return ligne * config->largeur + colonne;
}

/* ------------------------------------------------------------------------- */
/*  Image                                                                    */
/* ------------------------------------------------------------------------- */

/** @brief Vérifie les pointeurs et la taille du tampon de pixels.
 * @param image Image à contrôler. @return true si l’image est exploitable.
 */
/**
 * @brief Vérifie la validité d'une structure ImageMatrice_t avant écriture.
 *
 * @param image : Image à contrôler
 * @return true si les pointeurs sont valides et le tampon suffisamment grand
 */
bool imageValide(const ImageMatrice_t *image)
{
    if ((image == NULL) || (image->config == NULL) || (image->pixels == NULL))
    {
        return false;
    }
    uint32_t nbNecessaire = (uint32_t)image->config->largeur * image->config->hauteur;
    return (nbNecessaire > 0) && (image->nbPixels >= nbNecessaire);
}

/** @brief Éteint tous les pixels du tampon.
 * @param image Image à effacer. @return true si l’image est valide.
 */
/**
 * @brief Éteint tous les pixels de l'image (met chaque LED à COULEUR_NOIR).
 *
 * @param image : Image cible
 * @return true si succès, false si image invalide
 */
bool effacerImage(ImageMatrice_t *image)
{
    if (!imageValide(image))
    {
        return false;
    }
    for (uint16_t i = 0; i < image->nbPixels; i++)
    {
        image->pixels[i] = COULEUR_NOIR;
    }
    return true;
}

/** @brief Écrit une couleur à une coordonnée logique.
 * @param image Image cible. @param x Colonne. @param y Ligne. @param couleur Couleur à appliquer.
 * @return true si le pixel est écrit, false si l’image ou la coordonnée est invalide.
 */
/**
 * @brief Écrit la couleur d'un pixel aux coordonnées logiques (x, y).
 *
 * @param image : Image cible
 * @param x : Colonne logique
 * @param y : Ligne logique
 * @param couleur : Couleur à appliquer
 * @return true si le pixel est dans la matrice, false s'il est découpé ou invalide
 */
bool allumerPixel(ImageMatrice_t *image, int16_t x, int16_t y, Couleur_t couleur)
{
    if (!imageValide(image))
    {
        return false;
    }
    int32_t index = calculerIndexLed(image->config, x, y);
    if (index < 0)
    {
        return false; // Pixel hors matrice : découpage silencieux
    }
    image->pixels[index] = couleur;
    return true;
}

/* ------------------------------------------------------------------------- */
/*  Police et texte                                                          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Convertit une minuscule ASCII en majuscule (la police ne contient que des majuscules).
 *
 * @param caractere : Caractère à convertir
 * @return char : Caractère en majuscule (inchangé s'il ne s'agit pas d'une minuscule)
 */
static char convertirEnMajuscule(char caractere)
{
    if ((caractere >= 'a') && (caractere <= 'z'))
    {
        return (char)(caractere - 'a' + 'A');
    }
    return caractere;
}

/** @brief Recherche le glyphe d’un caractère dans la police bitmap.
 * @param caractere Caractère à rechercher. @return Glyphe trouvé ou glyphe '?' par défaut.
 */
/**
 * @brief Recherche le glyphe correspondant à un caractère ASCII dans la table POLICE.
 *
 * @param caractere : Caractère recherché
 * @return const Glyphe_t* : Pointeur vers le glyphe (ou '?' si non supporté)
 */
const Glyphe_t *obtenirGlyphe(char caractere)
{
    const Glyphe_t *glypheInconnu = NULL;
    char recherche = convertirEnMajuscule(caractere);

    for (size_t i = 0; i < NB_GLYPHES; i++)
    {
        if (POLICE[i].caractere == recherche)
        {
            return &POLICE[i];
        }
        if (POLICE[i].caractere == CARACTERE_INCONNU)
        {
            glypheInconnu = &POLICE[i];
        }
    }
    return glypheInconnu;
}

/** @brief Calcule la largeur du texte, espacements inter-caractères compris.
 * @param texte Chaîne terminée par '\0'. @return Largeur en colonnes, ou 0 si NULL/vide.
 */
/**
 * @brief Calcule la largeur totale d'une chaîne en pixels (espacements inclus).
 *
 * @param texte : Chaîne terminée par '\0'
 * @return uint16_t : Largeur en colonnes
 */
uint16_t calculerLargeurTexte(const char *texte)
{
    if (texte == NULL)
    {
        return 0;
    }
    uint16_t largeur = 0;
    for (const char *c = texte; *c != '\0'; c++)
    {
        if (c != texte)
        {
            largeur += POLICE_ESPACEMENT;
        }
        largeur += obtenirGlyphe(*c)->largeur;
    }
    return largeur;
}

/**
 * @brief Dessine un glyphe dans l'image.
 *
 * @param image : Image cible (supposée valide)
 * @param glyphe : Glyphe à dessiner (non NULL)
 * @param x : Colonne de gauche du glyphe
 * @param y : Ligne du haut du glyphe
 * @param couleur : Couleur du glyphe
 */
static void dessinerGlyphe(ImageMatrice_t *image, const Glyphe_t *glyphe, int16_t x, int16_t y, Couleur_t couleur)
{
    for (uint8_t colonne = 0; colonne < glyphe->largeur; colonne++)
    {
        uint8_t motif = glyphe->colonnes[colonne];
        for (uint8_t ligne = 0; ligne < POLICE_HAUTEUR; ligne++)
        {
            // Bit 0 = ligne du haut, bit 6 = ligne du bas
            if (motif & (1U << ligne))
            {
                allumerPixel(image, (int16_t)(x + colonne), (int16_t)(y + ligne), couleur);
            }
        }
    }
}

/** @brief Dessine les glyphes successifs dans le tampon de pixels.
 * @param image Image cible. @param texte Texte à dessiner. @param x Abscisse initiale. @param y Ordonnée initiale. @param couleur Couleur du texte.
 * @return true si les paramètres sont valides, false sinon.
 */
/**
 * @brief Dessine un texte complet dans l'image à partir de la position (x, y).
 *
 * @param image : Image cible
 * @param texte : Chaîne terminée par '\0'
 * @param x : Colonne de départ (peut être négative lors d'un défilement)
 * @param y : Ligne de départ
 * @param couleur : Couleur du texte
 * @return true si succès, false si paramètres invalides
 */
bool dessinerTexte(ImageMatrice_t *image, const char *texte, int16_t x, int16_t y, Couleur_t couleur)
{
    if (!imageValide(image) || (texte == NULL))
    {
        return false;
    }
    int16_t curseur = x;
    for (const char *c = texte; *c != '\0'; c++)
    {
        const Glyphe_t *glyphe = obtenirGlyphe(*c);
        // Inutile de dessiner les caractères complètement à droite de la matrice
        if (curseur >= (int16_t)image->config->largeur)
        {
            break;
        }
        dessinerGlyphe(image, glyphe, curseur, y, couleur);
        curseur = (int16_t)(curseur + glyphe->largeur + POLICE_ESPACEMENT);
    }
    return true;
}

/** @brief Calcule l’abscisse de départ pour centrer horizontalement le texte.
 * @param largeurTexte Largeur du texte. @param largeurMatrice Largeur disponible.
 * @return Position initiale, éventuellement négative si le texte dépasse.
 */
/**
 * @brief Calcule l'abscisse permettant de centrer horizontalement un texte.
 *
 * @param largeurTexte : Largeur du texte en colonnes
 * @param largeurMatrice : Largeur de la matrice en colonnes
 * @return int16_t : Abscisse de départ
 */
int16_t calculerPositionCentree(uint16_t largeurTexte, uint16_t largeurMatrice)
{
    return (int16_t)(((int32_t)largeurMatrice - (int32_t)largeurTexte) / 2);
}

/** @brief Calcule la position d’un texte pendant son défilement cyclique vers la gauche.
 * @param largeurTexte Largeur du texte. @param largeurMatrice Largeur disponible. @param pas Nombre de pas écoulés.
 * @return Abscisse de départ du texte.
 */
/**
 * @brief Calcule l'abscisse courante d'un texte défilant de droite à gauche.
 *
 * @param largeurTexte : Largeur du texte en colonnes
 * @param largeurMatrice : Largeur de la matrice en colonnes
 * @param pas : Index du pas de défilement
 * @return int16_t : Abscisse de départ
 */
int16_t calculerPositionDefilement(uint16_t largeurTexte, uint16_t largeurMatrice, uint32_t pas)
{
    uint32_t longueurCycle = (uint32_t)largeurMatrice + largeurTexte;
    if (longueurCycle == 0)
    {
        return 0;
    }
    return (int16_t)((int32_t)largeurMatrice - (int32_t)(pas % longueurCycle));
}

/* ------------------------------------------------------------------------- */
/*  Temps                                                                    */
/* ------------------------------------------------------------------------- */

/** @brief Formate un temps en centièmes au format secondes.centèmes.
 * @param centiemes Temps mesuré. @param tampon Zone de sortie. @param taille Capacité du tampon.
 * @return true si le formatage réussit, false si le tampon est absent ou trop petit.
 */
/**
 * @brief Formate un temps en centièmes de seconde au format « S.CC » (ex. 7.34).
 *
 * @param centiemes : Temps en centièmes de seconde
 * @param tampon : Tampon de sortie
 * @param taille : Taille du tampon
 * @return true si le formatage a réussi
 */
bool formaterTemps(uint32_t centiemes, char *tampon, size_t taille)
{
    if ((tampon == NULL) || (taille < TAILLE_TEXTE_TEMPS))
    {
        return false;
    }
    if (centiemes > TEMPS_MAX_CENTIEMES)
    {
        centiemes = TEMPS_MAX_CENTIEMES;
    }
    int nbEcrits = snprintf(tampon, taille, "%lu.%02lu",
                            (unsigned long)(centiemes / CENTIEMES_PAR_SECONDE),
                            (unsigned long)(centiemes % CENTIEMES_PAR_SECONDE));
    return (nbEcrits > 0) && ((size_t)nbEcrits < taille);
}

/** @brief Détermine si la phase courante du clignotement est allumée.
 * @param tempsMs Temps écoulé. @param periodeMs Durée du cycle (0 = fixe).
 * @return true pendant la première moitié du cycle, ou toujours si période nulle.
 */
/**
 * @brief Détermine si un élément clignotant est allumé (rapport cyclique 50 %).
 *
 * @param tempsMs : Temps écoulé depuis le début du clignotement (ms)
 * @param periodeMs : Période complète (ms), 0 = fixe
 * @return true si allumé, false si éteint
 */
bool calculerPhaseClignotement(uint32_t tempsMs, uint32_t periodeMs)
{
    if (periodeMs == 0)
    {
        return true;
    }
    return (tempsMs % periodeMs) < (periodeMs / 2);
}

/* ------------------------------------------------------------------------- */
/*  Luminosité                                                               */
/* ------------------------------------------------------------------------- */

/** @brief Convertit un pourcentage en valeur de luminosité FastLED (0..255).
 * @param pourcentage Luminosité demandée. @return Valeur saturée dans l’intervalle 0..255.
 */
/**
 * @brief Convertit un pourcentage de luminosité (0..100 %) en valeur 0..255.
 *
 * @param pourcentage : Luminosité demandée (%)
 * @return uint8_t : Valeur équivalente dans [0..255]
 */
uint8_t convertirPourcentageLuminosite(uint8_t pourcentage)
{
    if (pourcentage >= LUMINOSITE_POURCENT_MAX)
    {
        return (uint8_t)LUMINOSITE_VALEUR_MAX;
    }
    return (uint8_t)(((uint32_t)pourcentage * LUMINOSITE_VALEUR_MAX + (LUMINOSITE_POURCENT_MAX / 2U)) /
                     LUMINOSITE_POURCENT_MAX);
}
