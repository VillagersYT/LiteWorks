// Pendu : deviner un mot français lettre par lettre avant que le dessin soit
// terminé (10 erreurs). Lettres au clavier alpha de la calculatrice (sans
// appuyer sur Alpha) ou au clavier affiché (flèches + OK). Les accents sont
// ramenés à la lettre de base : E découvre é, è, ê et ë.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLevels[] = {"Facile", "Normal"};
enum { kActPlay = 1 };
constexpr int kMaxErrors = 10, kMaxLen = 14;

// Mots courants, séparés par une espace (UTF-8, minuscules ; accents
// limités à à â ç è é ê ë î ï ô ù û, présents dans la police).
const char kWords[] =
    // Animaux
    "chat chien cheval vache mouton cochon lapin souris renard loup ours tigre lion zèbre girafe éléphant "
    "singe dauphin baleine requin tortue grenouille serpent lézard abeille fourmi papillon araignée escargot "
    "hibou aigle corbeau pigeon canard poule poussin hérisson écureuil castor chameau panthère gorille "
    "kangourou pingouin phoque crabe homard méduse coccinelle libellule moustique taureau perroquet "
    "cigogne autruche hamster chouette mouette "
    // À manger
    "pomme poire banane cerise fraise framboise orange citron raisin pêche abricot ananas mangue melon "
    "pastèque tomate carotte salade poireau oignon haricot courgette aubergine radis navet chou épinard "
    "brocoli champignon pain fromage beurre gâteau biscuit chocolat confiture yaourt soupe omelette crêpe "
    "tarte bonbon miel sucre farine pâtes poisson jambon saucisse croissant baguette noisette amande "
    "vanille cannelle caramel tartine sandwich "
    // Maison et objets
    "maison fenêtre porte toit cuisine chambre salon escalier grenier garage table chaise armoire tiroir "
    "lampe miroir horloge bougie coussin tapis rideau oreiller couverture fourchette couteau cuillère "
    "assiette verre bouteille casserole parapluie valise cartable crayon stylo cahier livre gomme règle "
    "ciseaux classeur ordinateur téléphone télévision radio guitare piano violon tambour trompette "
    "clavier écran fauteuil étagère balai éponge savon serviette baignoire robinet "
    // Nature
    "montagne colline rivière fleuve océan plage falaise désert forêt prairie volcan glacier nuage soleil "
    "étoile planète comète tonnerre éclair orage neige pluie brouillard tempête arbre feuille racine "
    "branche fleur rose tulipe marguerite sapin chêne bouleau cactus herbe caillou sable vague lune ciel "
    "cascade grotte vallée marais rocher printemps automne hiver saison arbuste "
    // Ville et transports
    "voiture camion autobus vélo moto train métro tramway avion fusée bateau voilier hélicoptère tracteur "
    "ambulance boulangerie pharmacie hôpital école mairie musée théâtre cinéma bibliothèque marché église "
    "château pont tunnel route chemin quartier village capitale gare aéroport stade piscine jardin "
    // Corps et personnes
    "tête épaule genou cheville poignet coude oreille sourcil cheveux visage bouche menton docteur "
    "infirmier boulanger facteur jardinier pilote marin cuisinier musicien peintre sculpteur architecte "
    "professeur policier fermier pêcheur astronaute chevalier princesse sorcière dragon géant fantôme "
    "pirate robot voisin cousin famille enfant bébé "
    // Idées, école, jeux
    "aventure bonheur courage silence musique voyage vacances anniversaire cadeau surprise mystère trésor "
    "énigme histoire légende chanson poème théorème équation fraction triangle cercle carré rectangle "
    "losange cylindre pyramide calcul nombre virgule calculatrice alphabet dictionnaire grammaire "
    "orthographe football basket tennis natation escalade randonnée marathon ballon raquette patins "
    "toboggan balançoire puzzle domino échecs billard judo karaté gymnastique "
    // Vêtements, couleurs, qualités
    "chapeau casquette écharpe manteau pantalon chemise chaussette chaussure botte pyjama jupe robe "
    "cravate ceinture lunettes bracelet collier rouge jaune violet marron turquoise argent doré brillant "
    "joyeux timide rapide tranquille immense minuscule délicieux mystérieux magique gentil curieux "
    "célèbre fragile énorme lumière ombre secret miracle sourire câlin rêve fête";

// Lettre de base (a-z) d'un caractère, 0 si ce n'en est pas une.
char baseLetter(uint32_t cp) {
  if (cp >= 'a' && cp <= 'z') return (char)cp;
  switch (cp) {
    case 0xE0: case 0xE2: return 'a';
    case 0xE7: return 'c';
    case 0xE8: case 0xE9: case 0xEA: case 0xEB: return 'e';
    case 0xEE: case 0xEF: return 'i';
    case 0xF4: return 'o';
    case 0xF9: case 0xFB: return 'u';
    default: return 0;
  }
}

// Touches alpha de la calculatrice (même disposition que l'éditeur des Maths).
struct KeyLetter {
  Key key;
  char c;
};
constexpr KeyLetter kAlphaKeys[] = {
    {Key::Exp, 'a'},          {Key::Ln, 'b'},          {Key::Log, 'c'},
    {Key::Imaginary, 'd'},    {Key::Comma, 'e'},       {Key::Power, 'f'},
    {Key::Sine, 'g'},         {Key::Cosine, 'h'},      {Key::Tangent, 'i'},
    {Key::Pi, 'j'},           {Key::Sqrt, 'k'},        {Key::Square, 'l'},
    {Key::Seven, 'm'},        {Key::Eight, 'n'},       {Key::Nine, 'o'},
    {Key::LeftParenthesis, 'p'}, {Key::RightParenthesis, 'q'}, {Key::Four, 'r'},
    {Key::Five, 's'},         {Key::Six, 't'},         {Key::Multiplication, 'u'},
    {Key::Division, 'v'},     {Key::One, 'w'},         {Key::Two, 'x'},
    {Key::Three, 'y'},        {Key::Plus, 'z'},
};

// Traits du dessin (dans le panneau), dans l'ordre des erreurs.
struct Stroke {
  float ax, ay, bx, by;
};
const Stroke kStrokes[] = {
    {14, 132, 92, 132},  // socle
    {32, 132, 32, 14},   // poteau
    {32, 14, 98, 14},    // potence
    {32, 36, 54, 14},    // jambe de force
    {98, 14, 98, 32},    // corde
    {98, 43, 0, 0},      // tête (cercle)
    {98, 54, 98, 90},    // corps
    {98, 62, 82, 80},    // bras gauche
    {98, 62, 114, 80},   // bras droit
    {98, 90, 84, 114},   // jambe gauche
    {98, 90, 112, 114},  // jambe droite
};

class PenduGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    m_lastWord = -1;
    buildMenu();
  }

  bool playing() const override { return m_state == State::Playing; }
  void pause() override {
    if (m_state != State::Playing) return;
    m_state = State::Paused;
    m_stateMs = 0;
  }

  bool update(Shell& shell, const Input& in, uint32_t dtMs) override {
    float dt = (float)dtMs;
    m_stateMs += dt;
    if (m_state != State::Paused) {
      m_time += dt;
      m_errorMs += dt;
      m_revealMs += dt;
      if (m_shakeMs > 0) m_shakeMs -= dt;
    }
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.changed) buildMenu();
        if (r.action == kActPlay) newGame();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing: {
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        int col = m_cursor % 13, row = m_cursor / 13;
        if (in.pressed(Key::Left)) col = (col + 12) % 13;
        if (in.pressed(Key::Right)) col = (col + 1) % 13;
        if (in.pressed(Key::Up) || in.pressed(Key::Down)) row = 1 - row;
        m_cursor = row * 13 + col;
        if (in.confirm()) guess((char)('a' + m_cursor));
        for (const KeyLetter& k : kAlphaKeys) {
          if (in.pressed(k.key)) {
            m_cursor = k.c - 'a';
            guess(k.c);
          }
        }
        break;
      }
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Over:
        if (m_stateMs > 900.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    m_curX.target = (float)(m_cursor % 13);
    m_curY.target = (float)(m_cursor / 13);
    m_curX.step(dt * 0.001f);
    m_curY.step(dt * 0.001f);
    return true;
  }

  void draw(Canvas& c, const Palette& p) const override {
    drawBackdrop(c, p);
    if (m_state == State::Menu) {
      float intro = easeOutCubic(m_stateMs / 400.0f);
      drawMenuTitle(c, p, intro);
      m_menu.draw(c, p, intro);
      return;
    }
    drawGallows(c, p);
    drawInfo(c, p);
    drawWord(c, p);
    drawKeyboard(c, p);
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    } else if (m_state == State::Over) {
      char line[48];
      char* q = line;
      if (m_won) {
        mgAppend(q, "Série : ");
        mgAppendInt(q, m_data2->penduStreak);
        if (m_data2->penduStreak > 1 && m_data2->penduStreak == m_data2->penduBestStreak) mgAppend(q, " · Record !");
      } else {
        mgAppend(q, "Le mot : ");
        mgAppend(q, m_text);
      }
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 700.0f) / 250.0f), m_won ? "Gagné !" : "Perdu...", line,
               "OK : rejouer  Retour : menu", 160, 92);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kGx = 8, kGy = 8, kGw = 128, kGh = 140;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Nouveau mot", kActPlay);
    m_items[n++] = SettingItem::choice("Niveau", &m_data2->penduLevel, kLevels, 2);
    char* q = m_statsText;
    mgAppendInt(q, m_data2->penduWon);
    mgAppend(q, "/");
    mgAppendInt(q, m_data2->penduPlayed);
    mgAppend(q, " trouvés · meilleure série ");
    mgAppendInt(q, m_data2->penduBestStreak);
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  static int wordCount() {
    int n = 0;
    for (const char* s = kWords; *s; s++) {
      if (*s != ' ' && (s == kWords || s[-1] == ' ')) n++;
    }
    return n;
  }

  // Copie le n-ième mot (texte UTF-8 et caractères décodés).
  void loadWord(int index) {
    const char* s = kWords;
    for (int k = 0; k < index; k++) {
      while (*s && *s != ' ') s++;
      while (*s == ' ') s++;
    }
    int t = 0;
    m_len = 0;
    while (*s && *s != ' ' && t < (int)sizeof(m_text) - 1) {
      unsigned char b = (unsigned char)*s;
      uint32_t cp = b;
      int extra = b >= 0xE0 ? 2 : (b >= 0xC0 ? 1 : 0);
      if (extra) cp = b & (extra == 1 ? 0x1F : 0x0F);
      m_text[t++] = *s++;
      for (int e = 0; e < extra && *s; e++) {
        cp = (cp << 6) | ((unsigned char)*s & 0x3F);
        m_text[t++] = *s++;
      }
      if (m_len < kMaxLen) m_chars[m_len++] = (uint16_t)cp;
    }
    m_text[t] = 0;
  }

  void newGame() {
    int count = wordCount();
    int index;
    do {
      index = (int)(mgRandom() % (uint32_t)count);
    } while (index == m_lastWord && count > 1);
    m_lastWord = index;
    loadWord(index);
    m_used = 0;
    m_good = 0;
    m_errors = 0;
    m_errorMs = 1000;
    m_won = false;
    for (int i = 0; i < kMaxLen; i++) m_shown[i] = 0;
    if (m_data2->penduLevel == 0 && m_len > 2) {
      reveal(baseLetter(m_chars[0]));
      reveal(baseLetter(m_chars[m_len - 1]));
    }
    m_revealMs = 0;
    m_cursor = 0;
    m_curX.snap(0);
    m_curY.snap(0);
    m_data2->penduPlayed++;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  // Marque la lettre comme jouée ; renvoie le nombre de cases découvertes.
  int reveal(char letter) {
    if (letter < 'a' || letter > 'z') return 0;
    m_used |= 1u << (letter - 'a');
    int n = 0;
    for (int i = 0; i < m_len; i++) {
      if (baseLetter(m_chars[i]) == letter && !m_shown[i]) {
        m_shown[i] = 1;
        n++;
      }
    }
    if (n) m_good |= 1u << (letter - 'a');
    return n;
  }

  void guess(char letter) {
    if ((m_used >> (letter - 'a')) & 1) {
      m_shakeMs = 250;
      return;
    }
    int n = reveal(letter);
    if (n) {
      m_revealMs = 0;
      m_revealLetter = letter;
      bool all = true;
      for (int i = 0; i < m_len; i++) all &= m_shown[i] != 0 || baseLetter(m_chars[i]) == 0;
      if (all) end(true);
    } else {
      m_errors++;
      m_errorMs = 0;
      if (m_errors >= kMaxErrors) end(false);
    }
  }

  void end(bool won) {
    m_won = won;
    if (won) {
      m_data2->penduWon++;
      m_data2->penduStreak++;
      if (m_data2->penduStreak > m_data2->penduBestStreak) m_data2->penduBestStreak = m_data2->penduStreak;
    } else {
      m_data2->penduStreak = 0;
      for (int i = 0; i < m_len; i++) m_shown[i] = m_shown[i] ? m_shown[i] : 2;  // 2 : dévoilé à la fin
      m_revealMs = 0;
    }
    m_state = State::Over;
    m_stateMs = 0;
  }

  // Nombre de traits dessinés pour e erreurs (11 traits pour 10 erreurs : la
  // potence et sa jambe de force vont ensemble).
  static int strokesFor(int e) { return e <= 2 ? e : e + 1; }

  void drawGallows(Canvas& c, const Palette& p) const {
    drawGlass(c, p, kGx, kGy, kGw, kGh, 14);
    if (!c.intersects(kGx, kGy, kGw, kGh)) return;
    int total = strokesFor(m_errors), before = strokesFor(m_errors > 0 ? m_errors - 1 : 0);
    float t = easeOutCubic(saturate(m_errorMs / 380.0f));
    bool lost = m_state == State::Over && !m_won;
    Color ink = lost ? toColor(0xF87171) : p.text;
    for (int k = 0; k < total; k++) {
      float prog = k >= before ? t : 1.0f;
      const Stroke& s = kStrokes[k];
      float ox = kGx, oy = kGy;
      float w = k <= 3 ? 2.6f : 2.0f;
      if (k == 5) {
        c.strokeCircle(ox + s.ax, oy + s.ay, 11.0f * easeOutBack(prog), 2.0f, ink);
        continue;
      }
      float ex = lerp(s.ax, s.bx, prog), ey = lerp(s.ay, s.by, prog);
      c.fillCapsule(ox + s.ax, oy + s.ay, ox + ex, oy + ey, w, k <= 4 ? mix(ink, toColor(0xB45309), 0.45f) : ink);
    }
    if (m_state == State::Over && m_won) {
      c.drawTextCentered("Sauvé !", kGx + kGw / 2 + 6, kGy + 66, 2, toColor(0x4ADE80), alpha(m_stateMs / 300.0f));
    }
  }

  void drawInfo(Canvas& c, const Palette& p) const {
    const float x = 144, w = 170;
    drawGlass(c, p, x, kGy, w, kGh, 14);
    if (!c.intersects((int)x, kGy, (int)w, kGh)) return;
    char s[32];
    char* q = s;
    mgAppend(q, "Erreurs ");
    mgAppendInt(q, m_errors);
    mgAppend(q, " / ");
    mgAppendInt(q, kMaxErrors);
    *q = 0;
    c.drawText(s, (int)x + 12, kGy + 10, 1, p.text);
    for (int k = 0; k < kMaxErrors; k++) {
      bool on = k < kMaxErrors - m_errors;
      float cx = x + 18 + k * 15.5f, cy = kGy + 32;
      if (on) {
        c.fillCircle(cx, cy, 5, p.accent);
      } else {
        float pop = k == kMaxErrors - m_errors ? saturate(m_errorMs / 300.0f) : 1.0f;
        c.strokeCircle(cx, cy, 5, 1.2f, p.textDim, alpha(0.4f + 0.6f * pop));
      }
    }
    c.drawText("Lettres ratées", (int)x + 12, kGy + 50, 1, p.textDim);
    // Lettres ratées en majuscules, sur deux lignes.
    int n = 0;
    for (int k = 0; k < 26; k++) {
      if (!((m_used >> k) & 1) || ((m_good >> k) & 1)) continue;
      char l[2] = {(char)('A' + k), 0};
      c.drawText(l, (int)x + 12 + (n % 10) * 15, kGy + 66 + (n / 10) * 16, 2, toColor(0xF87171));
      n++;
    }
    q = s;
    mgAppend(q, "Série ");
    mgAppendInt(q, m_data2->penduStreak);
    mgAppend(q, " · record ");
    mgAppendInt(q, m_data2->penduBestStreak);
    *q = 0;
    c.drawText(s, (int)x + 12, kGy + 118, 1, p.textDim);
  }

  void drawWord(Canvas& c, const Palette& p) const {
    const int y = 154;
    if (!c.intersects(0, y, kScreenWidth, 32)) return;
    float step = m_len > 11 ? 22.0f : 24.0f;
    float x0 = 160 - step * m_len / 2;
    for (int i = 0; i < m_len; i++) {
      float x = x0 + i * step;
      c.fillCapsule(x + 3, y + 28, x + step - 5, y + 28, 1.3f, p.textDim);
      if (!m_shown[i]) continue;
      bool fresh = m_shown[i] == 2 || (baseLetter(m_chars[i]) == m_revealLetter && !(m_state == State::Over && !m_won));
      float t = fresh ? saturate(m_revealMs / 260.0f) : 1.0f;
      Color col = m_shown[i] == 2 ? toColor(0xF87171) : p.text;
      if (m_state == State::Over && m_won) col = toColor(0x4ADE80);
      int lift = (int)((1.0f - easeOutBack(t)) * 8);
      c.drawChar(m_chars[i], (int)(x + step / 2) - 7, y + 2 + lift, 3, col, alpha(t));
    }
  }

  void drawKeyboard(Canvas& c, const Palette& p) const {
    const float kw = 22, kh = 21, gap = 1.5f;
    const float x0 = 160 - 13 * (kw + gap) / 2, y0 = 190;
    if (!c.intersects(0, (int)y0 - 3, kScreenWidth, 50)) return;
    float shake = m_shakeMs > 0 ? fsin(m_shakeMs * 0.09f) * 2.5f : 0;
    for (int k = 0; k < 26; k++) {
      float x = x0 + (k % 13) * (kw + gap), y = y0 + (k / 13) * (kh + gap);
      bool used = (m_used >> k) & 1, good = (m_good >> k) & 1;
      Color bg = used ? (good ? toColor(0x16A34A) : toColor(0x7F1D1D)) : p.surface;
      c.fillRoundRect(x, y, kw, kh, 5, bg, used ? 200 : 170);
      char l[2] = {(char)('A' + k), 0};
      c.drawTextCentered(l, (int)(x + kw / 2) + 1, (int)y + 7, 1, used ? (good ? 0xFFFF : p.textDim) : p.text);
    }
    if (m_state == State::Playing) {
      float x = x0 + m_curX.value * (kw + gap) + shake;
      float y = y0 + m_curY.value * (kh + gap);
      c.strokeRoundRect(x - 1, y - 1, kw + 2, kh + 2, 6, 2.0f, p.accent, alpha(0.7f + 0.3f * fsin(m_time * 0.008f)));
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_errorMs = 0, m_revealMs = 0, m_shakeMs = 0;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_statsText[64] = {};
  char m_text[40] = {};  // mot en UTF-8
  uint16_t m_chars[kMaxLen] = {};
  uint8_t m_shown[kMaxLen] = {};
  int m_len = 0, m_errors = 0, m_cursor = 0, m_lastWord = -1;
  uint32_t m_used = 0, m_good = 0;  // bit k : lettre 'a' + k jouée / présente
  char m_revealLetter = 0;
  bool m_won = false;
  Spring m_curX, m_curY;
};

}  // namespace

void iconPendu(Canvas& c, float cx, float cy, float s, uint8_t a) {
  float w = s * 0.045f;
  Color wood = toColor(0xFDE68A);
  c.fillCapsule(cx - s * 0.36f, cy + s * 0.36f, cx + s * 0.05f, cy + s * 0.36f, w, wood, a);
  c.fillCapsule(cx - s * 0.24f, cy + s * 0.36f, cx - s * 0.24f, cy - s * 0.38f, w, wood, a);
  c.fillCapsule(cx - s * 0.24f, cy - s * 0.38f, cx + s * 0.18f, cy - s * 0.38f, w, wood, a);
  c.fillCapsule(cx + s * 0.18f, cy - s * 0.38f, cx + s * 0.18f, cy - s * 0.25f, w * 0.6f, 0xFFFF, a);
  c.strokeCircle(cx + s * 0.18f, cy - s * 0.15f, s * 0.1f, w * 0.8f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.18f, cy - s * 0.05f, cx + s * 0.18f, cy + s * 0.15f, w * 0.7f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.18f, cy, cx + s * 0.07f, cy + s * 0.1f, w * 0.7f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.18f, cy, cx + s * 0.29f, cy + s * 0.1f, w * 0.7f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.18f, cy + s * 0.15f, cx + s * 0.1f, cy + s * 0.3f, w * 0.7f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.18f, cy + s * 0.15f, cx + s * 0.26f, cy + s * 0.3f, w * 0.7f, 0xFFFF, a);
}

App* createPendu(void* m) {
  static_assert(sizeof(PenduGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) PenduGame();
}

}  // namespace lw
