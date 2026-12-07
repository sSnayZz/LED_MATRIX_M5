# Chronométrage escalade de vitesse – Afficheur & voyant « LED_MATRIX »

**Module INFO5 – Semestre 5 – 2026-2027**
**Pôle 2 – Communications & Affichages externes – Étudiant D**

> Gestion de l'afficheur géant extérieur (dalle WS2812B 8 × 40) et du voyant (matrice WS2812B 8 × 8)
> du M5Stack « VOIES ». Tâche FreeRTOS d'affichage externe qui attend des notifications/messages
> contenant les temps, textes et couleurs à afficher en grand.

---

## Sommaire

1. [Synoptique](#1-synoptique)
2. [Matériel et câblage](#2-matériel-et-câblage)
3. [Analyse fonctionnelle](#3-analyse-fonctionnelle)
4. [Architecture logicielle](#4-architecture-logicielle)
5. [Protocole de communication entre tâches](#5-protocole-de-communication-entre-tâches)
6. [Intégration avec la tâche « Gestion course »](#6-intégration-avec-la-tâche--gestion-course-)
7. [Compilation, téléversement et tests](#7-compilation-téléversement-et-tests)
8. [Tableau de tests](#8-tableau-de-tests)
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

Chaque M5Stack « VOIES » pilote **son** afficheur et **son** voyant (le programme est identique sur
les voies A et B).

## 2. Matériel et câblage

| Élément | Référence | Nb LED | Broche M5Stack Core2 | Remarque |
|---|---|---|---|---|
| Afficheur | Dalle souple WS2812B 8 × 40 | 320 | **GPIO32** (Port A, fil jaune) | colonnes en zigzag |
| Voyant | Matrice WS2812B 8 × 8 | 64 | **GPIO33** (Port A, fil blanc) | rempli d'une couleur unie |
| Alimentation | 5 V externe | – | GND commun avec le M5Stack | voir ci-dessous |

Toutes ces valeurs sont centralisées dans [`AfficheurConfig.h`](lib/AfficheurExterne/AfficheurConfig.h).

> ⚠️ **Alimentation** : une LED WS2812B consomme jusqu'à 60 mA en blanc à pleine puissance,
> soit ~23 A pour 384 LED. Le M5Stack ne peut **pas** alimenter les matrices : utiliser une
> alimentation 5 V externe et relier les masses. Le logiciel limite la puissance
> (`COURANT_MAX_AFFICHEUR_MA = 2000`, `COURANT_MAX_VOYANT_MA = 500`) grâce à
> `calculate_max_brightness_for_power_mW()` de FastLED.

> ℹ️ GPIO25 n'est pas utilisé : il pilote la barre de LED RGB interne (M5GO Bottom2) qui sert de
> voyant interne (autre étudiant).

### Câblage de la dalle (mapping x, y → n° de LED)

Les dalles souples 8 × N sont câblées colonne par colonne en zigzag :

```
 x →   0    1    2    3  ...  39
y=0    0   15   16   31  ...  319
y=1    1   14   17   30  ...
 ...
y=7    7    8   23   24  ...  312
```

Si l'affichage apparaît en miroir ou à l'envers, modifier `AFFICHEUR_ORIGINE_DROITE` /
`AFFICHEUR_ORIGINE_BAS` dans `AfficheurConfig.h`. La **mire de test** (bouton C) allume la LED n°0
en rouge et parcourt la chaîne en vert : elle permet de vérifier le sens de câblage.

## 3. Analyse fonctionnelle

### Ce qu'affichent les matrices selon l'état de la course

| État course | Afficheur 8 × 40 | Voyant 8 × 8 |
|---|---|---|
| ATTENTE – grimpeur absent | `0.00` bleu | rouge fixe |
| ATTENTE / PRÊT – grimpeur présent | `0.00` bleu | orange fixe |
| COMPTE À REBOURS | `READY` vert | vert synchronisé avec chaque bip |
| COURSE | temps courant bleu (1/100 s) | éteint |
| ARRIVÉE – 1er | temps figé vert | vert fixe |
| ARRIVÉE – 2nd | temps figé rouge | rouge fixe |
| FAUX DÉPART – fautif | `FAUX DEPART` rouge (défilant) | rouge clignotant |
| FAUX DÉPART – autre grimpeur | `FAUX DEPART` vert (défilant) | vert clignotant |
| ABANDON / TIMEOUT | `ABANDON` rouge clignotant | rouge fixe |

### Rendu

* Police bitmap 5 × 7, **chiffres à chasse fixe** (le chrono ne « saute » pas quand les chiffres changent).
* Texte ≤ 40 px : centré. Texte > 40 px : **défilement** de droite à gauche (`PERIODE_DEFILEMENT_MS`).
* Format du temps `S.CC` (ex. `7.34`, `50.00`), saturation à `999.99` (32 px, tient sur la dalle).
* Clignotement paramétrable pour l'afficheur et le voyant.

| Texte | Largeur (px) |
|---|---|
| `0.00` | 20 |
| `READY` | 29 |
| `50.00` | 26 |
| `999.99` | 32 |
| `FAUX DEPART` | 61 → défile |

### Maquettes d'affichage (LED_MATRIX & écran de test)

```
Afficheur 8 × 40 (ex. ARRIVÉE 1er, vert)         Voyant 8 × 8 (vert fixe)
+----------------------------------------+       +--------+
|          #####     ####  #  #          |       |########|
|             #         #  #  #          |       |########|
|            #       ###   #  #          |       |########|
|           #           #  #####         |       |########|
|           #     ##    #     #          |       |########|
|           #     ## ####     #          |       |########|
|                                        |       |########|
+----------------------------------------+       +--------+
             7.34  (centré)

Écran M5Stack Core2 (programme de test autonome)
+----------------------------------+
| Test LED_MATRIX                  |
|                                  |
|  4/9 COURSE                      |
|  Auto : NON                      |
|                                  |
| [Suivant]    [Auto]     [Mire]   |
+----------------------------------+
   Btn A       Btn B      Btn C
```

## 4. Architecture logicielle

```
chrono_escalade_afficheur/
├── platformio.ini
├── lib/
│   ├── MatriceLogique/          ← logique pure, sans Arduino : testable sur PC
│   │   ├── MatriceLogique.h       (mapping, police 5x7, texte, formatage temps, clignotement)
│   │   └── MatriceLogique.cpp
│   └── AfficheurExterne/        ← tâche FreeRTOS + pilote FastLED
│       ├── AfficheurConfig.h      (broches, taille, câblage, puissance, priorités)
│       ├── AfficheurExterne.h     (API publique thread-safe)
│       └── AfficheurExterne.cpp
├── src/main.cpp                 ← programme de test autonome (simule la gestion course)
└── test/test_matrice_logique/   ← tests unitaires Unity (pio test -e native)
```

```mermaid
classDiagram
    class MatriceLogique {
        +calculerIndexLed(config, x, y) int32
        +remplirImage(image, couleur) bool
        +allumerPixel(image, x, y, couleur) bool
        +dessinerTexte(image, texte, x, y, couleur) bool
        +calculerLargeurTexte(texte) uint16
        +calculerPositionCentree() int16
        +calculerPositionDefilement() int16
        +formaterTemps(centiemes, tampon, taille) bool
        +calculerPhaseClignotement(t, periode) bool
    }
    class AfficheurExterne {
        +demarrerAfficheurExterne() bool
        +afficherTempsExterne(centiemes, couleur) bool
        +afficherTexteExterne(texte, couleur) bool
        +afficherTexteClignotantExterne(texte, couleur, periode) bool
        +eteindreAfficheurExterne() bool
        +afficherMireExterne() bool
        +allumerVoyantExterne(couleur) bool
        +faireClignoterVoyantExterne(couleur, periode) bool
        +eteindreVoyantExterne() bool
        +reglerLuminositeExterne(lum) bool
        -tacheAfficheurExterne()
    }
    AfficheurExterne ..> MatriceLogique : utilise
    AfficheurExterne ..> FastLED : showLeds()
```

### Tâche `AfficheurExt`

| Paramètre | Valeur |
|---|---|
| Priorité | 2 (inférieure à la gestion course) |
| Cœur | 1 |
| Pile | 4096 octets |
| Réveil | notification (`ulTaskNotifyTake`) ou toutes les 20 ms si animation |
| Débit max | 50 trames/s (une trame de 320 LED dure ≈ 9,6 ms) |

```mermaid
flowchart TD
    A["ulTaskNotifyTake<br/>(attente notification ou pas d'animation)"] --> B["Lecture des boîtes aux lettres<br/>xQueueReceive(..., 0)"]
    B --> C{"Image afficheur<br/>modifiée ?"}
    C -- oui --> D["Rendu texte/temps → showLeds()"]
    C -- non --> E
    D --> E{"Voyant<br/>modifié ?"}
    E -- oui --> F["Remplissage couleur → showLeds()"]
    E -- non --> G
    F --> G["vTaskDelay(20 ms)<br/>limitation du débit"]
    G --> H{"Animation en cours ?<br/>(clignotement, défilement, mire)"}
    H -- oui : attente = 0 --> A
    H -- non : attente = portMAX_DELAY --> A
```

Une trame n'est envoyée que si l'image a réellement changé : en mode fixe, la tâche dort et ne
consomme aucun temps CPU.

## 5. Protocole de communication entre tâches

Conformément au cahier des charges, **aucune tâche n'accède aux variables d'une autre** : les autres
tâches appellent uniquement les fonctions de [`AfficheurExterne.h`](lib/AfficheurExterne/AfficheurExterne.h),
qui déposent une copie de la consigne dans une file FreeRTOS.

| Ressource RTOS | Type | Taille | Contenu | Écriture | Lecture |
|---|---|---|---|---|---|
| `boiteAfficheur` | Queue (boîte aux lettres) | 1 × `ContenuAfficheur_t` (40 o) | mode, texte, temps, couleur, clignotement | `xQueueOverwrite` | `xQueueReceive(…, 0)` |
| `boiteVoyant` | Queue (boîte aux lettres) | 1 × `EtatVoyant_t` | mode, couleur, période | `xQueueOverwrite` | `xQueueReceive(…, 0)` |
| `boiteLuminosite` | Queue (boîte aux lettres) | 1 × `uint8_t` | luminosité 0..255 | `xQueueOverwrite` | `xQueueReceive(…, 0)` |
| `handleTacheAfficheur` | Notification directe | – | « nouvelle consigne » | `xTaskNotifyGive` | `ulTaskNotifyTake` |

**Pourquoi des boîtes aux lettres (file de longueur 1 + `xQueueOverwrite`) ?**
L'afficheur représente un *état* et non une suite d'événements : seule la dernière consigne compte.
La gestion course peut envoyer le temps toutes les 10 ms sans jamais être bloquée et sans risque de
file pleine (le dernier temps — celui de l'arrivée — n'est jamais perdu).

```mermaid
sequenceDiagram
    participant GC as Gestion course
    participant BAL as boiteAfficheur (Queue 1)
    participant AFF as Tâche AfficheurExt
    participant LED as Dalle WS2812B
    GC->>BAL: afficherTempsExterne(734, BLEU) → xQueueOverwrite
    GC->>AFF: xTaskNotifyGive
    AFF->>BAL: xQueueReceive(…, 0)
    AFF->>AFF: formaterTemps → "7.34", dessinerTexte
    AFF->>LED: showLeds() (≈ 9,6 ms)
    GC->>BAL: afficherTempsExterne(735, BLEU) (écrase)
    GC->>BAL: afficherTempsExterne(736, BLEU) (écrase)
    AFF->>BAL: xQueueReceive → 736 (dernière valeur)
```

## 6. Intégration avec la tâche « Gestion course »

```cpp
#include "AfficheurExterne.h"

void setup() {
    ...
    if (!demarrerAfficheurExterne()) { /* gestion d'erreur */ }
}

// Dans la machine à états de la gestion course :
case ETAT_ATTENTE:
    afficherTempsExterne(0, COULEUR_BLEU);
    allumerVoyantExterne(grimpeurPresent ? COULEUR_ORANGE : COULEUR_ROUGE);
    break;
case ETAT_COMPTE_A_REBOURS:
    afficherTexteExterne("READY", COULEUR_VERT);
    // à chaque bip : allumerVoyantExterne(COULEUR_VERT); puis eteindreVoyantExterne();
    break;
case ETAT_COURSE:
    afficherTempsExterne(tempsCentiemes, COULEUR_BLEU);   // toutes les 10 ms
    break;
case ETAT_ARRIVEE:
    afficherTempsExterne(tempsFinal, premier ? COULEUR_VERT : COULEUR_ROUGE);
    allumerVoyantExterne(premier ? COULEUR_VERT : COULEUR_ROUGE);
    break;
case ETAT_FAUX_DEPART:
    afficherTexteExterne("FAUX DEPART", fautif ? COULEUR_ROUGE : COULEUR_VERT);
    faireClignoterVoyantExterne(fautif ? COULEUR_ROUGE : COULEUR_VERT, 400);
    break;
```

* Les fonctions sont **non bloquantes** et utilisables depuis n'importe quelle tâche (pas depuis une ISR).
* Elles retournent `false` si la tâche n'est pas démarrée ou si un paramètre est `NULL`.
* Pour ajouter un affichage (ex. nom du grimpeur, classement), il suffit d'appeler
  `afficherTexteExterne()` : les textes longs défilent automatiquement.
* Si un autre module utilise FastLED (barre de LED interne), il doit lui aussi utiliser
  `controleur.showLeds()` plutôt que `FastLED.show()` afin de ne pas rafraîchir les matrices
  depuis une autre tâche.

## 7. Compilation, téléversement et tests

Prérequis : VS Code + PlatformIO (cf. document « VSCode_PlatformIO_M5Stack_Core2 »).

| Action | Commande |
|---|---|
| Compiler | `pio run -e m5stack-core2` |
| Téléverser | `pio run -e m5stack-core2 -t upload` |
| Moniteur série | `pio device monitor` |
| Tests unitaires (sur PC) | `pio test -e native` |

### Programme de test autonome (`src/main.cpp`)

Une tâche `Scenario` simule la gestion course (étudiant A) et envoie exactement les consignes qui
seront envoyées lors de l'intégration. Une tâche `Boutons` scrute les boutons et la liaison série.

| Bouton | Série | Action |
|---|---|---|
| A (gauche) | `a` | Étape suivante du scénario |
| B (milieu) | `b` | Déroulement automatique complet (2,5 s par étape) |
| C (droite) | `c` | Mire de test du câblage |

Étapes : ATTENTE (absent) → ATTENTE (présent) → COMPTE À REBOURS (3 bips, voyant synchronisé) →
COURSE (chrono 1/100 s) → ARRIVÉE 1er → ARRIVÉE 2nd → FAUX DÉPART fautif → FAUX DÉPART autre →
ABANDON.

## 8. Tableau de tests

### Tests unitaires automatisés (`pio test -e native`) – 18 tests, tous validés

| Fonction testée | Cas testés | Résultat attendu |
|---|---|---|
| `calculerIndexLed` | zigzag colonnes : (0,0), (0,7), (1,0), (1,7), (39,0), (39,7) | 0, 7, 15, 8, 319, 312 |
| `calculerIndexLed` | câblage par lignes progressif et zigzag | (1,1) → 9 / 14 |
| `calculerIndexLed` | origine en bas à droite | (39,7) → 0 |
| `calculerIndexLed` | bijection sur les 320 pixels | chaque LED utilisée une seule fois |
| `calculerIndexLed` | x/y négatifs, x = 40, y = 8, config NULL | -1 |
| `imageValide` & co | image NULL, pixels NULL, tampon trop petit | `false`, aucune écriture |
| `remplirImage` / `effacerImage` | remplissage vert puis effacement | 320 puis 0 pixels allumés |
| `allumerPixel` | pixel (1,0) ; pixel (40,0) | LED 15 bleue ; `false` (découpé) |
| `obtenirGlyphe` | 'A', 'a', '#' | 'A', 'A', '?' |
| `calculerLargeurTexte` | NULL, "", "0.00", "READY", "999.99", "FAUX DEPART" | 0, 0, 20, 29, 32, > 40 |
| `dessinerTexte` | "I" en (0,0) ; "I" en x = -2 ; texte NULL | 11 px ; 2 px ; `false` |
| `calculerPositionCentree` | 20/40, 40/40, 50/40 | 10, 0, -5 |
| `calculerPositionDefilement` | pas 0, 40, 99, 100 (texte 60 px) | 40, 0, -59, 40 |
| `formaterTemps` | 0, 5, 734, 5000, 99999, 0xFFFFFFFF | "0.00", "0.05", "7.34", "50.00", "999.99", "999.99" |
| `formaterTemps` | tampon NULL, tampon de 4 octets | `false` |
| `calculerPhaseClignotement` | période 0 ; t = 0, 199, 200, 399, 400 (période 400) | vrai ; V, V, F, F, V |

### Tests sur cible (programme de test)

| # | Test | Procédure | Résultat attendu | OK |
|---|---|---|---|---|
| 1 | Démarrage | Téléverser, mettre sous tension | Écran « Test LED_MATRIX », afficheur `0.00` bleu, voyant rouge | ☐ |
| 2 | Mire / câblage | Bouton C | LED en haut à gauche rouge, chenillard vert colonne par colonne en zigzag | ☐ |
| 3 | Orientation texte | Bouton A depuis la mire | `0.00` lisible, centré, non inversé | ☐ |
| 4 | Grimpeur présent | Bouton A | Voyant orange | ☐ |
| 5 | Compte à rebours | Bouton A | `READY` vert, 3 bips (2 graves + 1 aigu), voyant vert synchronisé | ☐ |
| 6 | Chrono | (automatique) | Temps bleu qui défile au 1/100 s sans scintillement ni saut de position | ☐ |
| 7 | Arrivée | Bouton A pendant la course | Temps figé vert, voyant vert | ☐ |
| 8 | 2nd | Bouton A | Temps rouge, voyant rouge | ☐ |
| 9 | Faux départ | Bouton A | `FAUX DEPART` défile en rouge, voyant clignote rouge (400 ms) | ☐ |
| 10 | Scénario complet | Bouton B | Toutes les étapes s'enchaînent puis retour en ATTENTE | ☐ |
| 11 | Robustesse : matrices débranchées | Débrancher DIN | Aucun blocage du M5Stack, les boutons répondent | ☐ |
| 12 | Robustesse : flot de consignes | Étape COURSE (100 consignes/s) | Pas de blocage de la tâche scénario, affichage fluide | ☐ |
| 13 | Consommation | Ampèremètre sur l'alim 5 V, étape ARRIVÉE | < 2,5 A | ☐ |

## 9. Relevés oscilloscope

À réaliser sur GPIO32 (DIN afficheur) :

| Mesure | Valeur théorique WS2812B | Valeur mesurée |
|---|---|---|
| Période d'un bit | 1,25 µs (800 kHz) | _à compléter_ |
| T0H (bit 0, niveau haut) | 0,40 µs ± 150 ns | _à compléter_ |
| T1H (bit 1, niveau haut) | 0,80 µs ± 150 ns | _à compléter_ |
| Durée d'une trame (320 LED × 24 bits) | 9,6 ms | _à compléter_ |
| Reset (niveau bas entre trames) | > 50 µs | _à compléter_ |
| Période des trames en mode COURSE | ≥ 20 ms | _à compléter_ |

<!-- Ajouter les captures dans docs/ : ![Trame](docs/trame_ws2812b.png) -->

## 10. Branches Git

| Branche | Contenu |
|---|---|
| `main` | Module de l'étudiant D + programme de test autonome + tests unitaires |
| `M5Stack_VOIES` | Programme complet des M5Stack « VOIES » (intégration avec les autres étudiants) |

L'étudiant D n'intervient pas sur le M5Stack « JUGE » (pas d'afficheur externe).
