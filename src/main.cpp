#include <new>

#include "apps/about_app.h"
#include "apps/arena_app.h"
#include "apps/chess_app.h"
#include "apps/connect4_app.h"
#include "apps/converter_app.h"
#include "apps/flashcards_app.h"
#include "apps/g2048_app.h"
#include "apps/mines_app.h"
#include "apps/minigames/hub_app.h"
#include "apps/exit_app.h"
#include "apps/maths_app.h"
#include "apps/notes_app.h"
#include "apps/plugin_app.h"
#include "apps/python_app.h"
#include "apps/settings_app.h"
#include "apps/snake_app.h"
#include "apps/themes_app.h"
#include "apps/time_app.h"
#include "core/input.h"
#include "core/renderer.h"
#include "platform/platform.h"
#include "ui/shell.h"

using namespace lw;

// Les gros objets vivent en mémoire statique plutôt que sur la pile, limitée
// sur la calculatrice. Ils sont construits ici, à l'exécution : une app
// externe n'exécute pas les constructeurs globaux.
template <class T, class... Args>
static T* construct(Args... args) {
  alignas(T) static unsigned char storage[sizeof(T)];
  return new (storage) T(args...);
}

int main(int, char*[]) {
  platform::init();

  // Apps installées, dans l'ordre du carrousel. Les kExtensions premières
  // s'activent / se désactivent dans Paramètres > Extensions (Maths en tête,
  // puis Temps qui regroupe minuteur et chronomètre). Thèmes et À propos
  // s'ouvrent depuis Paramètres ; « Quitter »
  // est la seule sortie de LiteWorks.
  App* themes = construct<ThemesApp>();
  App* about = construct<AboutApp>();
  // Emplacements des plugins script (données externes, section PLUG) : un
  // stockage par emplacement (construct<T> n'en a qu'un par type).
  alignas(PluginApp) static unsigned char pluginStorage[Package::kMaxPlugins][sizeof(PluginApp)];
  PluginApp* plugins[Package::kMaxPlugins];
  for (int i = 0; i < Package::kMaxPlugins; i++) plugins[i] = new (pluginStorage[i]) PluginApp();
  // Mini-jeux : une petite app par jeu (le jeu lui-même est construit à
  // l'ouverture, dans une réserve commune).
  alignas(MiniGameApp) static unsigned char miniStorage[MiniGameApp::kCount][sizeof(MiniGameApp)];
  MiniGameApp* mini[MiniGameApp::kCount];
  for (int i = 0; i < MiniGameApp::kCount; i++) mini[i] = new (miniStorage[i]) MiniGameApp(i);
  // Grosses apps (Maths, Échecs, Python) : seule leur tuile est construite
  // ici ; l'app elle-même vit dans la réserve commune (core/app_arena.h), à
  // partir de son ouverture et jusqu'à ce qu'une autre grosse app la prenne.
  alignas(ArenaApp) static unsigned char arenaTiles[5][sizeof(ArenaApp)];
  App* maths = new (arenaTiles[0]) ArenaApp(MathsApp::kTile);
  App* chess = new (arenaTiles[1]) ArenaApp(ChessApp::kTile);
  App* python = new (arenaTiles[2]) ArenaApp(PythonApp::kTile);
  App* notes = new (arenaTiles[3]) ArenaApp(NotesApp::kTile);
  App* cards = new (arenaTiles[4]) ArenaApp(FlashcardsApp::kTile);
  // Ordre du carrousel : Maths en tête, Temps (minuteur, chronomètre), puis
  // les jeux, Python et les autres outils.
  App* const apps[] = {maths,                     construct<TimeApp>(),
                       construct<SnakeApp>(),     chess,
                       construct<Connect4App>(),  construct<G2048App>(),
                       construct<MinesApp>(),
                       mini[0], mini[1], mini[2], mini[3], mini[4],
                       mini[5], mini[6], mini[7], mini[8], mini[9],
                       mini[10], mini[11], mini[12], mini[13], mini[14],
                       mini[15],                  python,
                       notes,                     cards,
                       construct<ConverterApp>(),
                       plugins[0],                plugins[1],
                       plugins[2],                plugins[3],
                       plugins[4],                plugins[5],
                       plugins[6],                plugins[7],
                       construct<SettingsApp>(themes, about), construct<ExitApp>()};
  static_assert(Shell::kMaxExtensions == Shell::kBuiltinExtensions + Package::kMaxPlugins,
                "emplacements des extensions");
  static_assert(Package::kBuiltinCount == Shell::kBuiltinExtensions, "extensions intégrées");

  Shell& shell = *construct<Shell>(apps, (int)(sizeof(apps) / sizeof(apps[0])), Shell::kMaxExtensions);
  for (int i = 0; i < Package::kMaxPlugins; i++) {
    plugins[i]->setPlugin(i, i < shell.package().pluginCount() ? &shell.package().plugin(i) : nullptr);
  }
  shell.refreshLayout();  // ordre et dossiers de l'accueil (noms des plugins connus)
  Renderer& renderer = *construct<Renderer>();
  Input input;

  uint32_t last = platform::millis();
  uint32_t frameMs = 0;
  float smoothDt = 16.0f;
  while (!shell.quitRequested() && !platform::quitRequested()) {
    uint32_t now = platform::millis();
    uint32_t raw = min<uint32_t>(now - last, 50);  // pas de saut après une pause
    last = now;
    // Pas de temps lissé : une image plus lente que les autres ne fait plus
    // « sauter » les animations, l'écart est réparti sur les suivantes (même
    // durée totale, mouvement plus régulier).
    smoothDt += ((float)raw - smoothDt) * 0.35f;
    uint32_t dt = (uint32_t)(smoothDt + 0.5f);

    input.update(platform::keyboardState(), now);
    shell.update(input, dt);
    if (shell.takeFullRedraw()) renderer.invalidate();

    if (shell.needsRedraw()) {
      shell.clearDirty();
      // Synchro écran seulement si l'image tient dans une trame : sinon
      // l'attente ferait perdre une trame entière à chaque image.
      if (frameMs < 12) platform::waitForVBlank();
      uint32_t start = platform::millis();
      renderer.render(shell);
      platform::present();
      frameMs = platform::millis() - start;
      shell.setFrameTime(frameMs);
    } else {
      // En sortie de veille, tout renvoyer (au cas où l'écran aurait été effacé).
      if (shell.asleep()) renderer.invalidate();
      // Rien n'anime : on économise la batterie. En veille aussi la lecture
      // du clavier reste rapide, sinon un appui bref sur ON/OFF passerait
      // entre deux lectures.
      platform::sleepMs(shell.asleep() ? 15 : 8);
    }
  }

  shell.shutdown();
  platform::prepareExit();
  platform::shutdown();
  return 0;
}
