#include "apps/plugin_app.h"

#include "core/app_arena.h"
#include "script/vm.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

// Machine virtuelle partagée par tous les plugins et la console Python (un
// seul ouvert à la fois, script::sharedVm()).
static script::Vm& vm() { return script::sharedVm(); }
// Message d'erreur découpé en lignes (un seul plugin ouvert : partagé).
static constexpr int kErrorLines = 4;
static constexpr int kErrorLineSize = 64;
static char s_errorText[kErrorLines][kErrorLineSize];
static int s_errorLineCount = 0;

static_assert(script::Vm::kStoreSlots == Shell::kPluginSlots, "cases sauvegardées des plugins");

const char* PluginApp::name() const { return m_plugin ? m_plugin->name : "Plugin"; }

const char* PluginApp::description() const { return m_plugin ? m_plugin->description : ""; }

Color PluginApp::tint() const { return toColor(m_plugin ? m_plugin->tint : 0x64748B); }

bool PluginApp::active() const { return script::sharedVmOwner() == this && AppArena::owns(this); }

// Icône 32x32 à 1 bit par pixel, agrandie en blocs alignés sur les pixels de
// l'écran (pas de joints entre les lignes) : une bande de rectangles par ligne.
void PluginApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  const uint8_t* icon = m_plugin ? m_plugin->icon : nullptr;
  bool empty = true;
  for (int i = 0; icon && i < 128 && empty; i++) empty = icon[i] == 0;
  if (empty) {
    // Pas d'icône : accolades de code « { } ».
    float h = size * 0.56f, w = size * 0.17f, t = size * 0.06f;
    for (int side = -1; side <= 1; side += 2) {
      float x = cx + side * size * 0.24f, tip = x - side * w * 0.6f;
      c.fillCapsule(x, cy - h * 0.5f, tip, cy - h * 0.35f, t, 0xFFFF, alpha);
      c.fillCapsule(tip, cy - h * 0.35f, tip, cy - h * 0.1f, t, 0xFFFF, alpha);
      c.fillCapsule(tip, cy - h * 0.1f, tip - side * w * 0.6f, cy, t, 0xFFFF, alpha);
      c.fillCapsule(tip - side * w * 0.6f, cy, tip, cy + h * 0.1f, t, 0xFFFF, alpha);
      c.fillCapsule(tip, cy + h * 0.1f, tip, cy + h * 0.35f, t, 0xFFFF, alpha);
      c.fillCapsule(tip, cy + h * 0.35f, x, cy + h * 0.5f, t, 0xFFFF, alpha);
    }
    return;
  }
  float x0 = cx - size * 0.5f, y0 = cy - size * 0.5f, step = size / 32.0f;
  if (!c.intersects(ifloor(x0), ifloor(y0), iceil(size) + 1, iceil(size) + 1)) return;
  for (int row = 0; row < 32; row++) {
    int ya = ifloor(y0 + row * step + 0.5f), yb = ifloor(y0 + (row + 1) * step + 0.5f);
    if (yb <= ya || !c.intersects(ifloor(x0), ya, iceil(size) + 1, yb - ya)) continue;
    const uint8_t* bits = icon + row * 4;
    int col = 0;
    while (col < 32) {
      if (!((bits[col >> 3] >> (7 - (col & 7))) & 1)) {
        col++;
        continue;
      }
      int start = col;
      while (col < 32 && ((bits[col >> 3] >> (7 - (col & 7))) & 1)) col++;
      int xa = ifloor(x0 + start * step + 0.5f), xb = ifloor(x0 + col * step + 0.5f);
      if (xb > xa) c.fillRect(xa, ya, xb - xa, yb - ya, 0xFFFF, alpha);
    }
  }
}

void PluginApp::enter(Shell& shell) {
  AppArena::acquire(this);  // la machine virtuelle est au début de la réserve
  script::sharedVmOwner() = this;
  m_firstFrame = true;
  m_leaving = false;
  m_errorShown = false;
  m_errorMs = 0;
  if (!m_plugin) {
    vm().load(nullptr, 0);
  } else if (vm().load(m_plugin->code, m_plugin->codeSize)) {
    Input none;
    script::Host host{&none, &shell.palette(), shell.pluginStore(m_index)};
    vm().display().beginFrame();
    vm().runInit(host);
    vm().display().endFrame();
  }
  if (vm().failed()) prepareError();
  // exit() pendant l'initialisation : sortie à la première mise à jour (le
  // Shell ne peut pas refermer une app en cours d'ouverture).
  if (vm().exitRequested()) m_leaving = true;
}

void PluginApp::leave(Shell& shell) {
  if (m_leaving) return;
  m_leaving = true;
  finish(shell);
}

bool PluginApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (!active() || vm().failed()) {
    if (m_errorShown && m_errorMs < 300.0f) {
      m_errorMs += (float)dtMs;
      if (in.pressed(Key::Back)) leave(shell);
      return true;  // apparition de l'écran d'erreur
    }
    if (in.pressed(Key::Back)) leave(shell);
    return false;
  }
  if (m_leaving) {
    // exit() demandé pendant l'initialisation.
    m_leaving = false;
    leave(shell);
    return false;
  }

  script::Host host{&in, &shell.palette(), shell.pluginStore(m_index)};
  script::DisplayList& display = vm().display();
  display.beginFrame();
  if (in.pressed(Key::Back)) {
    bool stay = false;
    vm().callOnBack(host, stay);
    if (!vm().failed() && (!stay || vm().exitRequested())) {
      display.endFrame();
      leave(shell);
      return false;
    }
  }
  if (!vm().failed() && !vm().exitRequested()) vm().callUpdate(host, dtMs);
  if (vm().failed()) {
    prepareError();
    return true;
  }
  bool changed = display.endFrame();
  if (vm().exitRequested()) leave(shell);
  bool first = m_firstFrame;
  m_firstFrame = false;
  return changed || first;
}

// Découpe le message en lignes d'au plus 260 pixels (coupure aux espaces).
void PluginApp::prepareError() {
  m_errorShown = true;
  m_errorMs = 0;
  s_errorLineCount = 0;
  const char* text = vm().error();
  const int maxWidth = 260;
  while (*text && s_errorLineCount < kErrorLines) {
    while (*text == ' ') text++;
    char* line = s_errorText[s_errorLineCount];
    int length = 0, lastSpace = -1;
    const char* spaceAt = nullptr;
    const char* p = text;
    while (*p && length < kErrorLineSize - 5) {
      // Copie un caractère UTF-8 entier.
      const char* next = p + 1;
      while ((*next & 0xC0) == 0x80) next++;
      int n = (int)(next - p);
      if (length + n >= kErrorLineSize - 1) break;
      for (int i = 0; i < n; i++) line[length + i] = p[i];
      line[length + n] = 0;
      if (Canvas::textWidth(line, 1) > maxWidth) break;
      if (*p == ' ') {
        lastSpace = length;
        spaceAt = p;
      }
      length += n;
      p = next;
    }
    if (*p && lastSpace > 0) {  // coupe au dernier espace
      length = lastSpace;
      p = spaceAt + 1;
    }
    line[length] = 0;
    s_errorLineCount++;
    if (p == text) break;  // sécurité : aucune progression
    text = p;
  }
}

void PluginApp::drawError(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  float o = saturate(m_errorMs / 250.0f);
  float e = easeOutCubic(o);
  float y = lerp(52.0f, 36.0f, e);
  drawGlass(c, p, 16, y, 288, 168, -1, o);
  uint8_t a = alpha(o);
  int ty = (int)y + 14;
  c.drawTextCentered("Erreur dans le plugin", 160, ty, 2, p.text, a);
  c.drawTextCentered(name(), 160, ty + 22, 1, p.textDim, a);
  int ly = ty + 46;
  for (int i = 0; i < s_errorLineCount; i++) {
    c.drawTextCentered(s_errorText[i], 160, ly, 1, p.text, a);
    ly += 14;
  }
  int line = vm().errorLine();
  if (line > 0) {
    char text[24] = "ligne ";
    char digits[8];
    int n = 0, k = 6;
    for (int v = line; v > 0 && n < 7; v /= 10) digits[n++] = (char)('0' + v % 10);
    while (n) text[k++] = digits[--n];
    text[k] = 0;
    c.drawTextCentered(text, 160, ty + 112, 2, p.accent, a);
  }
  c.drawTextCentered("Retour : quitter", 160, ty + 140, 1, p.textDim, a);
}

void PluginApp::draw(Canvas& c, const Palette& p) const {
  if (!active()) {
    drawBackdrop(c, p);
    return;
  }
  if (vm().failed()) {
    drawError(c, p);
    return;
  }
  const script::DisplayList& display = vm().display();
  // Le fond du thème, sauf si l'image commence par tout recouvrir.
  if (!display.coversScreen()) drawBackdrop(c, p);
  display.replay(c, p);
}

}  // namespace lw
