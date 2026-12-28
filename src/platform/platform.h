#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/color.h"
#include "core/geometry.h"

// Couche matérielle. Deux implémentations :
//   platform_eadk.cpp — calculatrice (API EADK des apps externes)
//   platform_sdl.cpp  — simulateur PC (SDL2)
namespace lw::platform {

void init();
void shutdown();
// Avant de rendre la main au système : attend le relâchement des touches puis
// vide la file d'événements du système (sinon l'appui sur OK qui a confirmé
// « Quitter » est lu par le menu NumWorks, qui relance LiteWorks).
void prepareExit();

void pushRect(const Rect& rect, const Color* pixels);
void waitForVBlank();
void present();  // fin de frame (le simulateur affiche la fenêtre)

uint64_t keyboardState();
bool quitRequested();  // fenêtre du simulateur fermée

uint32_t millis();
void sleepMs(uint32_t ms);
uint32_t random();

// Rétroéclairage 0..255 (pour la mise en veille).
void setBacklight(uint8_t level);
uint8_t backlight();

// Vraie extinction par le système, si ON/OFF est en attente : la calculatrice
// s'éteint, puis la fonction rend la main au rallumage. L'écran est à redessiner.
void systemSuspend();
// Au réveil : l'écran affiche-t-il vraiment ce qu'on lui envoie ? (petit
// motif envoyé puis relu en bas à droite ; l'image suivante l'efface).
bool displayResponds();
// Tout l'écran d'une seule couleur, sans passer par le rendu (rapide).
void fillScreen(Color color);

// Tension brute de la batterie en volts, < 0 si indisponible (ou pas activée).
// Mesure bruitée : à filtrer (core/battery).
float batteryVoltage();
bool batteryCharging();
bool usbPlugged();  // câble branché (en charge ou charge terminée)

// Appels au noyau hors API officielle (calculatrice). Ils ne sont tentés
// qu'une fois validés par la sauvegarde (voir Shell : un plantage pendant un
// essai les désactive pour toujours).
// Retire le « point de retour HOME » du système : il ne peut plus renvoyer de
// force au menu NumWorks. Renvoie true si c'est vérifié.
bool lockHomeKey();
// Active la lecture de la batterie ; renvoie false si la mesure est absurde.
bool enableBattery();

// Heure locale du système en ms depuis 1970, si la plateforme en a une.
bool wallClockMs(int64_t& localEpochMs);
// Simulateur (tests) : extensions imposées par LW_EXTENSIONS (masque), -1 sinon.
int forcedExtensions();
// Tests (simulateur) : extensions activées en plus (LW_ENABLE_EXT, masque), 0 sinon.
uint64_t extraExtensions();
// Simulateur (anciens scénarios) : LW_FLAT_HOME, accueil sans dossiers.
bool flatHome();
// Assistant du premier lancement autorisé (simulateur : pas dans les scénarios).
bool firstRunAllowed();

// Données installées avec l'app (thèmes, fonds d'écran). nullptr si aucune.
const uint8_t* externalData(size_t& size);

// Espace de fichiers de la calculatrice (celui des scripts Python), pour
// sauvegarder. model : 0 inconnu, 1 N0110/N0115, 2 N0120, 3 simulateur.
struct FileSpace {
  uint8_t* base;
  uint32_t size;
  int model;
};
bool fileSpace(FileSpace& out);  // false : introuvable ou signature invalide
void fileSpaceChanged();         // après une écriture (le simulateur enregistre)

}  // namespace lw::platform
