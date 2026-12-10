# Chronométrage escalade de vitesse – Afficheur & voyant « LED_MATRIX »

**Module INFO5 – Semestre 5 – 2026-2027**
**Pôle 2 – Communications & Affichages externes – Étudiant D**

> Gestion de l'afficheur géant extérieur (matrice WS2812B 8 × 40 : chrono, textes) et du voyant
> (matrice WS2812B 8 × 8 : couleur unie fixe ou clignotante) du M5Stack « VOIES ».
> Module conçu pour être **facilement intégrable** avec le code des autres binômes (aucune
> dépendance à M5Unified ni à la logique métier, API publique minimale et thread-safe).

---

## Sommaire

1. [Synoptique](#1-synoptique)
2. [Matériel et câblage](#2-matériel-et-câblage)
3. [Analyse fonctionnelle](#3-analyse-fonctionnelle)
4. [Architecture logicielle](#4-architecture-logicielle)
5. [Protocole de communication entre tâches](#5-protocole-de-communication-entre-tâches)
6. [Intégration avec les autres binômes](#6-intégration-avec-les-autres-binômes)
7. [Réglage de la luminosité](#7-réglage-de-la-luminosité)
8. [Compilation, téléversement et tests](#8-compilation-téléversement-et-tests)
9. [Relevés oscilloscope](#9-relevés-oscilloscope)
10. [Branches Git](#10-branches-git)

---

## 1. Synoptique

```mermaid
flowchart LR
    subgraph M5V["M5Stack « VOIES » (A ou B)"]
        GC["Tâche Gestion course<br/>(étudiants A/B)"]
        COM["Tâche Communication<br/>ESP-NOW (étudiant C)"]
        IHM["Tâche IHM<br/>(pôle 3)"]
        AFF["Tâche AfficheurExt<br/>(étudiant D)"]
        GC -- "API AfficheurExterne<br/>(boîtes aux lettres + notification)" --> AFF
        COM -- Queue --> GC
        GC <--> IHM
    end
    AFF -- "GPIO32 – DIN (800 kHz)" --> DALLE["Afficheur WS2812B<br/>8 × 40 LED"]
    AFF -- "GPIO33 – DIN (800 kHz)" --> VOY["Voyant WS2812B<br/>8 × 8 LED"]
```

Chaque M5Stack « VOIES » pilote **son** afficheur 8 × 40 et **son** voyant 8 × 8 (programme identique
sur les voies A et B).

## 2. Matériel et câblage

| Élément | Rôle | Matériel | Nb LED | Broche M5Stack Core2 |
|---|---|---|---|---|
| Afficheur | Chronomètre, textes (`READY`, `FAUX DEPART`, ...) | Dalle souple WS2812B 8 × 40 | 320 | **GPIO32** (Port A, fil jaune) |
| Voyant | Voyant lumineux (couleur unie fixe ou clignotante) | Matrice WS2812B 8 × 8 | 64 | **GPIO33** (Port A, fil blanc) |
| Alimentation | Alimentation des matrices | 5 V externe (GND commun) | – | GND commun avec le M5Stack |

Toutes les broches, le câblage et la luminosité par défaut sont regroupés dans
[`AfficheurConfig.h`](lib/AfficheurExterne/AfficheurConfig.h).

> ⚠️ **Alimentation** : 384 LED WS2812B consomment jusqu'à ~23 A en blanc à pleine puissance.
> Utiliser une alimentation 5 V externe (GND commun). Le logiciel applique par défaut une limite
> de courant (`COURANT_MAX_AFFICHEUR_MA = 2000`, `COURANT_MAX_VOYANT_MA = 500`, réglable à `0`
> pour désactiver).

> ℹ️ GPIO25 n'est pas utilisé : il pilote la barre de LED RGB interne (M5GO Bottom2).

## 3. Analyse fonctionnelle

| État course | Afficheur 8 × 40 | Voyant 8 × 8 |
|---|---|---|
| ATTENTE – grimpeur absent | `0.00` bleu | rouge fixe |
| ATTENTE / PRÊT – grimpeur présent | `0.00` bleu | orange fixe |
| COMPTE À REBOURS | `READY` vert | vert synchronisé avec les bips |
| COURSE | temps courant bleu (1/100 s) | éteint |
| ARRIVÉE – 1er | temps figé vert | vert fixe |
| ARRIVÉE – 2nd | temps figé rouge | rouge fixe |
| FAUX DÉPART – fautif | `FAUX DEPART` rouge (défilant) | rouge clignotant |
| FAUX DÉPART – autre grimpeur | `FAUX DEPART` vert (défilant) | vert clignotant |

### Rendu sur l'afficheur 8 × 40

* Police bitmap 5 × 7, **chiffres à chasse fixe** (le chrono ne « saute » pas).
* Texte ≤ 40 px : centré. Texte > 40 px : **défilement** automatique de droite à gauche.
* Format du temps `S.CC` (ex. `0.00`, `7.34`, `50.00`), saturation à `999.99`.

## 4. Architecture logicielle

```
chrono_escalade_afficheur/
├── platformio.ini
├── lib/                         ← Seul dossier à copier lors de l'intégration !
│   ├── MatriceLogique/          ← logique pure (sans Arduino : testable sur PC)
│   │   ├── MatriceLogique.h
│   │   └── MatriceLogique.cpp
│   └── AfficheurExterne/        ← tâche FreeRTOS + pilote FastLED
│       ├── AfficheurConfig.h      (broches, câblage, luminosité par défaut, limites)
│       ├── AfficheurExterne.h     (API publique minimale, thread-safe)
│       └── AfficheurExterne.cpp
├── src/main.cpp                 ← programme de test autonome (non nécessaire à l'intégration)
└── test/test_matrice_logique/   ← tests unitaires Unity (pio test -e native)
```

### API publique (`AfficheurExterne.h`)

```cpp
// Démarrage (une fois dans setup)
bool demarrerAfficheurExterne(void);

// Afficheur 8x40 (chrono, textes)
bool afficherTempsExterne(uint32_t centiemes, Couleur_t couleur);
bool afficherTexteExterne(const char *texte, Couleur_t couleur);
bool eteindreAfficheurExterne(void);

// Voyant 8x8
bool allumerVoyantExterne(Couleur_t couleur);
bool faireClignoterVoyantExterne(Couleur_t couleur, uint16_t periodeMs);
bool eteindreVoyantExterne(void);

// Luminosité (0 à 100 %)
bool reglerLuminositeExterne(uint8_t pourcentage);
bool reglerLuminositeAfficheur(uint8_t pourcentage);
bool reglerLuminositeVoyant(uint8_t pourcentage);
```

### Tâche `AfficheurExt`

| Paramètre | Valeur |
|---|---|
| Priorité | 2 (inférieure à la gestion course) |
| Cœur | 1 |
| Pile | 4096 octets |
| Réveil | notification (`ulTaskNotifyTake`) ou périodique (20 ms) uniquement si animation |
| Débit max | 50 trames/s (trame de 320 LED ≈ 9,6 ms) |

## 5. Protocole de communication entre tâches

**Aucune tâche n'accède directement aux variables d'une autre** : toutes les consignes passent par
des boîtes aux lettres FreeRTOS (files de longueur 1 écrites avec `xQueueOverwrite`) et réveillent
la tâche par notification directe (`xTaskNotifyGive`).

| Ressource RTOS | Type | Taille | Contenu |
|---|---|---|---|
| `boiteAfficheur` | Queue (boîte aux lettres) | 1 × `ContenuAfficheur_t` | mode, texte ou temps, couleur |
| `boiteVoyant` | Queue (boîte aux lettres) | 1 × `EtatVoyant_t` | mode, couleur, période |
| `boiteLuminositeAfficheur` | Queue (boîte aux lettres) | 1 × `uint8_t` | luminosité 8 × 40 (0..255) |
| `boiteLuminositeVoyant` | Queue (boîte aux lettres) | 1 × `uint8_t` | luminosité 8 × 8 (0..255) |
| `handleTacheAfficheur` | Notification directe | – | réveil sur nouvelle consigne |

## 6. Intégration avec les autres binômes

1. Copier les deux dossiers `lib/MatriceLogique/` et `lib/AfficheurExterne/` dans le dossier `lib/`
   du projet commun.
2. Ajouter `fastled/FastLED@^3.10.3` dans `lib_deps` du `platformio.ini` commun.
3. Appeler `demarrerAfficheurExterne()` dans `setup()`, puis utiliser les fonctions de
   `AfficheurExterne.h` depuis n'importe quelle tâche (hors ISR) :

```cpp
#include "AfficheurExterne.h"

void setup() {
    ...
    demarrerAfficheurExterne();
    reglerLuminositeExterne(30); // optionnel : 0 à 100 %
}

// Exemples d'appels depuis la tâche « Gestion course » :
afficherTempsExterne(0, COULEUR_BLEU);
allumerVoyantExterne(grimpeurPresent ? COULEUR_ORANGE : COULEUR_ROUGE);

afficherTexteExterne("READY", COULEUR_VERT);
afficherTempsExterne(tempsCentiemes, COULEUR_BLEU);
afficherTempsExterne(tempsFinal, premier ? COULEUR_VERT : COULEUR_ROUGE);
allumerVoyantExterne(premier ? COULEUR_VERT : COULEUR_ROUGE);

afficherTexteExterne("FAUX DEPART", fautif ? COULEUR_ROUGE : COULEUR_VERT);
faireClignoterVoyantExterne(fautif ? COULEUR_ROUGE : COULEUR_VERT, 400);
```

* Le module ne dépend **pas** de `M5Unified` (aucun conflit si une autre bibliothèque M5 est utilisée).
* Le rafraîchissement utilise `controleur->showLeds()` et non `FastLED.show()`, afin de ne pas
  perturber la barre de LED interne (GPIO25) si un autre module utilise aussi FastLED.

## 7. Réglage de la luminosité

* **Par défaut (compilation)** : modifier `LUMINOSITE_PAR_DEFAUT_PCT` (`0` à `100` %) dans
  [`AfficheurConfig.h`](lib/AfficheurExterne/AfficheurConfig.h).
* **En cours d'exécution** :
  * `reglerLuminositeExterne(pourcentage)` : règle les deux matrices ensemble (`0` à `100` %).
  * `reglerLuminositeAfficheur(pourcentage)` : règle uniquement l'afficheur 8 × 40.
  * `reglerLuminositeVoyant(pourcentage)` : règle uniquement le voyant 8 × 8.

## 8. Compilation, téléversement et tests

| Action | Commande |
|---|---|
| Compiler | `pio run -e m5stack-core2` |
| Téléverser | `pio run -e m5stack-core2 -t upload` |
| Moniteur série | `pio device monitor` |
| Tests unitaires (sur PC) | `pio test -e native` |

### Programme de test autonome (`src/main.cpp`)

| Bouton | Action |
|---|---|
| A (gauche) | Étape suivante (Attente absent → présent → READY → Course → Arrivée 1er → 2nd → Faux départ) |
| B (milieu) | Diminuer la luminosité (`-10 %`) |
| C (droite) | Augmenter la luminosité (`+10 %`) |

### Tests unitaires (`pio test -e native`) – 19 tests

Couvre `MatriceLogique` : mapping 8 × 40 (zigzag, origines, hors matrice, bijection), validation et
effacement d'image, police 5 × 7, découpage, centrage, défilement, formatage temps `S.CC`,
clignotement et conversion luminosité `% → 0..255`.

## 9. Relevés oscilloscope

À réaliser sur GPIO32 (DIN afficheur) :

| Mesure | Valeur théorique WS2812B | Valeur mesurée |
|---|---|---|
| Période d'un bit | 1,25 µs (800 kHz) | _à compléter_ |
| T0H (bit 0, niveau haut) | 0,40 µs ± 150 ns | _à compléter_ |
| T1H (bit 1, niveau haut) | 0,80 µs ± 150 ns | _à compléter_ |
| Durée d'une trame (320 LED × 24 bits) | 9,6 ms | _à compléter_ |
| Reset (niveau bas entre trames) | > 50 µs | _à compléter_ |

## 10. Branches Git

| Branche | Contenu |
|---|---|
| `main` | Module autonome de l'étudiant D + programme de test minimal + tests unitaires |
| `M5Stack_VOIES` | Programme complet des M5Stack « VOIES » (intégration avec les autres étudiants) |
