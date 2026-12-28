// Compilateur LiteScript : source (langage proche de Python) -> bytecode LSB1
// exécuté par la machine virtuelle de LiteWorks (src/script/).
//
// Fichier autonome, sans dépendance ni étape de construction :
//   - navigateur : <script src="compiler.js"> définit window.LiteScript ;
//   - Node : const LiteScript = require("./compiler.js").
//
//   LiteScript.compile(source)
//     -> { ok, bytecode: Uint8Array | null, errors: [{ line, column, message }] }
//
// Le langage et le format du bytecode sont décrits dans docs/litescript.md.
// Les numéros d'opcodes et de fonctions intégrées doivent rester identiques à
// ceux de src/script/bytecode.h.
(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module.exports) module.exports = api;
  if (typeof window !== "undefined") window.LiteScript = api;
  else if (root && typeof root === "object") root.LiteScript = api;
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  var VERSION = "1.0.0";
  var FORMAT_VERSION = 1;

  // --- Opcodes (identiques à src/script/bytecode.h) -------------------------

  var OP = {
    PUSH_NONE: 1, PUSH_TRUE: 2, PUSH_FALSE: 3,
    PUSH_INT8: 4, PUSH_INT32: 5, PUSH_FLOAT: 6, PUSH_STR: 7,
    LOAD_LOCAL: 8, STORE_LOCAL: 9, LOAD_GLOBAL: 10, STORE_GLOBAL: 11,
    POP: 12, DUP: 13, DUP2: 14,
    ADD: 15, SUB: 16, MUL: 17, DIV: 18, FLOORDIV: 19, MOD: 20, POW: 21,
    EQ: 22, NE: 23, LT: 24, LE: 25, GT: 26, GE: 27,
    BAND: 28, BOR: 29, BXOR: 30, SHL: 31, SHR: 32,
    NEG: 33, NOT: 34, BNOT: 35,
    JUMP: 36, JUMP_IF_FALSE: 37, JUMP_IF_FALSE_OR_POP: 38, JUMP_IF_TRUE_OR_POP: 39,
    CALL: 40, CALL_BUILTIN: 41, RETURN: 42, RETURN_NONE: 43,
    BUILD_LIST: 44, INDEX_GET: 45, INDEX_SET: 46, RANGE_TEST: 47,
  };

  // --- Fonctions intégrées (identiques à src/script/bytecode.h) ------------
  // [nom, numéro, nb min d'arguments, nb max]. Les noms commençant par « $ »
  // ne sont pas accessibles directement (constantes de thème, méthodes).

  var BUILTINS = [
    ["len", 0, 1, 1], ["str", 1, 1, 1], ["int", 2, 1, 1], ["float", 3, 1, 1],
    ["abs", 4, 1, 1], ["min", 5, 1, 8], ["max", 6, 1, 8], ["round", 7, 1, 1],
    ["floor", 8, 1, 1], ["sqrt", 9, 1, 1], ["sin", 10, 1, 1], ["cos", 11, 1, 1],
    ["atan2", 12, 2, 2], ["random", 13, 0, 2], ["millis", 14, 0, 0], ["rgb", 15, 3, 3],
    ["key_down", 16, 1, 1], ["key_pressed", 17, 1, 1],
    ["clear", 18, 1, 1], ["rect", 19, 5, 5], ["round_rect", 20, 6, 6], ["circle", 21, 4, 4],
    ["ring", 22, 5, 5], ["line", 23, 6, 6], ["text", 24, 3, 5], ["text_center", 25, 3, 5],
    ["text_width", 26, 1, 2], ["background", 27, 0, 0], ["glass", 28, 4, 5],
    ["store_get", 29, 1, 1], ["store_set", 30, 2, 2], ["exit", 31, 0, 0],
    ["$append", 32, 2, 2], ["$pop", 33, 1, 2],
    ["$accent", 34, 0, 0], ["$text", 35, 0, 0], ["$text_dim", 36, 0, 0], ["$surface", 37, 0, 0],
  ];
  var BUILTIN_BY_NAME = {};
  BUILTINS.forEach(function (b) {
    BUILTIN_BY_NAME[b[0]] = { id: b[1], min: b[2], max: b[3] };
  });
  var METHODS = { append: "$append", pop: "$pop" };

  // --- Constantes ------------------------------------------------------------
  // Touches : mêmes indices que src/core/keys.h (eadk_key_t).

  var CONSTANTS = {
    LEFT: 0, UP: 1, DOWN: 2, RIGHT: 3, OK: 4, BACK: 5, EXE: 52,
    K_SHIFT: 12, K_ALPHA: 13, K_XNT: 14, K_VAR: 15, K_TOOLBOX: 16, K_BACKSPACE: 17,
    K_EXP: 18, K_LN: 19, K_LOG: 20, K_I: 21, K_COMMA: 22, K_POWER: 23,
    K_SIN: 24, K_COS: 25, K_TAN: 26, K_PI: 27, K_SQRT: 28, K_SQUARE: 29,
    K7: 30, K8: 31, K9: 32, K_LPAREN: 33, K_RPAREN: 34,
    K4: 36, K5: 37, K6: 38, K_TIMES: 39, K_DIVIDE: 40,
    K1: 42, K2: 43, K3: 44, K_PLUS: 45, K_MINUS: 46,
    K0: 48, K_DOT: 49, K_EE: 50, K_ANS: 51,
    WIDTH: 320, HEIGHT: 240,
    WHITE: 0xffffff, BLACK: 0x000000, GRAY: 0x6b7280, RED: 0xef4444, ORANGE: 0xf97316,
    YELLOW: 0xfacc15, GREEN: 0x22c55e, CYAN: 0x06b6d4, BLUE: 0x3b82f6, PURPLE: 0xa855f7,
    PINK: 0xec4899,
  };
  var FLOAT_CONSTANTS = { PI: Math.PI };
  var THEME_CONSTANTS = { ACCENT: "$accent", TEXT: "$text", TEXT_DIM: "$text_dim", SURFACE: "$surface" };

  var KEYWORDS = {
    def: 1, return: 1, if: 1, elif: 1, else: 1, while: 1, for: 1, in: 1, break: 1,
    continue: 1, pass: 1, global: 1, and: 1, or: 1, not: 1, True: 1, False: 1, None: 1,
    // Réservés (Python) : refusés avec un message clair.
    class: 1, import: 1, from: 1, lambda: 1, try: 1, except: 1, finally: 1, with: 1,
    yield: 1, del: 1, is: 1, as: 1, assert: 1, raise: 1, nonlocal: 1,
  };
  var UNSUPPORTED = {
    class: "les classes ne sont pas prises en charge",
    import: "import n'est pas nécessaire : toutes les fonctions sont déjà disponibles",
    from: "import n'est pas nécessaire : toutes les fonctions sont déjà disponibles",
    lambda: "lambda n'est pas pris en charge : utilisez def",
    try: "try / except n'est pas pris en charge",
    except: "try / except n'est pas pris en charge",
    finally: "try / except n'est pas pris en charge",
    with: "with n'est pas pris en charge",
    yield: "yield n'est pas pris en charge",
    del: "del n'est pas pris en charge (utilisez .pop())",
    is: "« is » n'est pas pris en charge : utilisez ==",
    as: "« as » n'est pas pris en charge",
    assert: "assert n'est pas pris en charge",
    raise: "raise n'est pas pris en charge",
    nonlocal: "nonlocal n'est pas pris en charge (pas de fonctions imbriquées)",
  };

  // Limites (vérifiées aussi par la machine virtuelle).
  var MAX_GLOBALS = 128;
  var MAX_LOCALS = 64;
  var MAX_FUNCTIONS = 255;
  var MAX_CODE = 65535;
  var MAX_STRINGS = 4096;
  var MAX_LIST_LITERAL = 255;
  var MAX_ARGS = 16;

  function CompileError(line, column, message) {
    this.line = line;
    this.column = column;
    this.message = message;
  }

  function fail(node, message) {
    throw new CompileError(node ? node.line : 1, node ? node.col : 1, message);
  }

  // --- Analyse lexicale -----------------------------------------------------

  var OPERATORS = [
    "**=", "//=", ">>=", "<<=",
    "**", "//", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>",
    "+", "-", "*", "/", "%", "<", ">", "=", "(", ")", "[", "]", ",", ":", ".", "&", "|", "^", "~",
  ];

  function isLetter(c) {
    return /[A-Za-z_]/.test(c) || (c > "\x7f" && /\p{L}/u.test(c));
  }
  function isDigit(c) {
    return c >= "0" && c <= "9";
  }

  function tokenize(src) {
    src = src.replace(/\r\n?/g, "\n");
    if (src.length && src[src.length - 1] !== "\n") src += "\n";
    var tokens = [];
    var indents = [0];
    var i = 0, line = 1, lineStart = 0, depth = 0, atLineStart = true;
    var brackets = [];

    function tok(type, value, col) {
      tokens.push({ type: type, value: value, line: line, col: col });
    }
    function err(col, message) {
      throw new CompileError(line, col, message);
    }

    while (i < src.length) {
      if (atLineStart && depth === 0) {
        var width = 0, j = i;
        while (src[j] === " " || src[j] === "\t") {
          width += src[j] === "\t" ? 4 - (width % 4) : 1;
          j++;
        }
        if (src[j] === "\n" || src[j] === "#" || j >= src.length) {
          // Ligne vide ou commentaire : n'influe pas sur l'indentation.
          while (j < src.length && src[j] !== "\n") j++;
          i = j + 1;
          line++;
          lineStart = i;
          continue;
        }
        var col0 = j - lineStart + 1;
        var top = indents[indents.length - 1];
        if (width > top) {
          indents.push(width);
          tok("INDENT", null, col0);
        } else if (width < top) {
          while (width < indents[indents.length - 1]) {
            indents.pop();
            tok("DEDENT", null, col0);
          }
          if (width !== indents[indents.length - 1]) {
            err(col0, "indentation incohérente : ce retrait ne correspond à aucun bloc précédent");
          }
        }
        i = j;
        atLineStart = false;
      }
      var c = src[i];
      var col = i - lineStart + 1;
      if (c === "\n") {
        if (depth === 0) tok("NEWLINE", null, col);
        i++;
        line++;
        lineStart = i;
        atLineStart = depth === 0;  // entre parenthèses : la ligne continue
        continue;
      }
      if (c === " " || c === "\t") {
        i++;
        continue;
      }
      if (c === "#") {
        while (i < src.length && src[i] !== "\n") i++;
        continue;
      }
      if (c === "\\" && src[i + 1] === "\n") {
        i += 2;
        line++;
        lineStart = i;
        continue;
      }
      if (isDigit(c) || (c === "." && isDigit(src[i + 1] || ""))) {
        var start = i, value, isFloat = false;
        if (c === "0" && (src[i + 1] === "x" || src[i + 1] === "X")) {
          i += 2;
          while (/[0-9a-fA-F_]/.test(src[i] || "")) i++;
          var hex = src.slice(start + 2, i).replace(/_/g, "");
          if (!hex) err(col, "nombre hexadécimal incomplet");
          value = parseInt(hex, 16);
          if (value > 0xffffffff) err(col, "nombre trop grand (32 bits au maximum)");
          value = value | 0;  // 0xFFFFFFFF -> -1, comme un entier 32 bits
        } else if (c === "0" && (src[i + 1] === "b" || src[i + 1] === "B")) {
          i += 2;
          while (/[01_]/.test(src[i] || "")) i++;
          var bin = src.slice(start + 2, i).replace(/_/g, "");
          if (!bin) err(col, "nombre binaire incomplet");
          value = parseInt(bin, 2);
          if (value > 0xffffffff) err(col, "nombre trop grand (32 bits au maximum)");
          value = value | 0;
        } else {
          while (isDigit(src[i] || "") || src[i] === "_") i++;
          if (src[i] === "." && !(src[i + 1] === "." )) {
            isFloat = true;
            i++;
            while (isDigit(src[i] || "") || src[i] === "_") i++;
          }
          if (src[i] === "e" || src[i] === "E") {
            var k = i + 1;
            if (src[k] === "+" || src[k] === "-") k++;
            if (isDigit(src[k] || "")) {
              isFloat = true;
              i = k;
              while (isDigit(src[i] || "")) i++;
            }
          }
          var text = src.slice(start, i).replace(/_/g, "");
          if (isFloat) {
            value = parseFloat(text);
          } else {
            if (text.length > 1 && text[0] === "0" && /[1-9]/.test(text)) {
              err(col, "un nombre entier ne commence pas par 0 (écrivez " + text.replace(/^0+/, "") + ")");
            }
            value = parseInt(text, 10);
            if (value > 2147483647) {
              err(col, "nombre entier trop grand (2147483647 au maximum ; écrivez " + text + ".0 pour un décimal)");
            }
          }
        }
        if (isLetter(src[i] || "")) err(i - lineStart + 1, "nombre mal écrit");
        tok(isFloat ? "FLOAT" : "INT", value, col);
        continue;
      }
      if (isLetter(c)) {
        var s = i;
        while (i < src.length && (isLetter(src[i]) || isDigit(src[i]))) i++;
        var name = src.slice(s, i);
        tok(KEYWORDS[name] ? "KW" : "NAME", name, col);
        continue;
      }
      if (c === '"' || c === "'") {
        var quote = c, out = "";
        if (src.substr(i, 3) === quote + quote + quote) {
          err(col, "les textes sur plusieurs lignes (\"\"\") ne sont pas pris en charge");
        }
        i++;
        for (;;) {
          if (i >= src.length || src[i] === "\n") err(col, "texte non terminé : il manque le guillemet " + quote);
          var ch = src[i];
          if (ch === quote) {
            i++;
            break;
          }
          if (ch === "\\") {
            var e = src[i + 1];
            i += 2;
            if (e === "n") out += "\n";
            else if (e === "t") out += "\t";
            else if (e === "\\") out += "\\";
            else if (e === "'") out += "'";
            else if (e === '"') out += '"';
            else if (e === "0") out += "\0";
            else if (e === "x" && /^[0-9a-fA-F]{2}$/.test(src.substr(i, 2))) {
              out += String.fromCharCode(parseInt(src.substr(i, 2), 16));
              i += 2;
            } else if (e === "\n") {
              line++;
              lineStart = i;
            } else err(i - 1 - lineStart, "séquence d'échappement inconnue : \\" + (e || ""));
            continue;
          }
          out += ch;
          i++;
        }
        tok("STR", out, col);
        continue;
      }
      var op = null;
      for (var o = 0; o < OPERATORS.length; o++) {
        if (src.substr(i, OPERATORS[o].length) === OPERATORS[o]) {
          op = OPERATORS[o];
          break;
        }
      }
      if (!op) {
        if (c === "!") err(col, "« ! » n'existe pas : utilisez not");
        if (c === "{" || c === "}") err(col, "les dictionnaires { } ne sont pas pris en charge");
        if (c === "@" || c === "$" || c === "?" || c === "`") err(col, "caractère inattendu « " + c + " »");
        err(col, "caractère inattendu « " + c + " »");
      }
      if (op === "(" || op === "[") {
        depth++;
        brackets.push({ op: op, line: line, col: col });
      } else if (op === ")" || op === "]") {
        var open = brackets.pop();
        if (!open) err(col, "« " + op + " » sans « " + (op === ")" ? "(" : "[") + " » correspondant");
        if ((open.op === "(") !== (op === ")")) {
          err(col, "« " + op + " » ne correspond pas à « " + open.op + " » (ligne " + open.line + ")");
        }
        depth--;
      }
      tok("OP", op, col);
      i += op.length;
    }
    if (brackets.length) {
      var b = brackets[brackets.length - 1];
      throw new CompileError(b.line, b.col, "« " + b.op + " » jamais refermé");
    }
    if (tokens.length && tokens[tokens.length - 1].type !== "NEWLINE") tok("NEWLINE", null, 1);
    while (indents.length > 1) {
      indents.pop();
      tok("DEDENT", null, 1);
    }
    tok("EOF", null, 1);
    return tokens;
  }

  // --- Analyse syntaxique ---------------------------------------------------

  function Parser(tokens) {
    this.t = tokens;
    this.p = 0;
  }
  Parser.prototype.peek = function (k) {
    return this.t[Math.min(this.p + (k || 0), this.t.length - 1)];
  };
  Parser.prototype.next = function () {
    var t = this.t[this.p];
    if (this.p < this.t.length - 1) this.p++;
    return t;
  };
  Parser.prototype.is = function (type, value) {
    var t = this.peek();
    return t.type === type && (value === undefined || t.value === value);
  };
  Parser.prototype.isOp = function (v) {
    return this.is("OP", v);
  };
  Parser.prototype.isKw = function (v) {
    return this.is("KW", v);
  };
  Parser.prototype.describe = function (t) {
    switch (t.type) {
      case "NEWLINE": return "la fin de la ligne";
      case "INDENT": return "un retrait (indentation) inattendu";
      case "DEDENT": return "la fin du bloc";
      case "EOF": return "la fin du programme";
      case "STR": return "un texte";
      case "INT": case "FLOAT": return "le nombre " + t.value;
      default: return "« " + t.value + " »";
    }
  };
  Parser.prototype.expectOp = function (v, context) {
    if (!this.isOp(v)) {
      var t = this.peek();
      fail(t, "« " + v + " » attendu" + (context ? " " + context : "") + ", trouvé " + this.describe(t));
    }
    return this.next();
  };
  Parser.prototype.expectName = function (context) {
    var t = this.peek();
    if (t.type !== "NAME") {
      if (t.type === "KW") fail(t, "« " + t.value + " » est un mot réservé, il ne peut pas servir de nom" + (context ? " (" + context + ")" : ""));
      fail(t, "nom attendu" + (context ? " " + context : "") + ", trouvé " + this.describe(t));
    }
    return this.next();
  };
  Parser.prototype.expectNewline = function () {
    var t = this.peek();
    if (t.type === "NEWLINE") return this.next();
    if (t.type === "EOF" || t.type === "DEDENT") return t;
    if (t.type === "OP" && t.value === "=") fail(t, "affectation inattendue ici");
    if (t.type === "OP" && t.value === ",") fail(t, "virgule inattendue (les tuples et l'affectation multiple a, b = ... ne sont pas pris en charge)");
    if (t.type === "OP" && t.value === ":") fail(t, "« : » inattendu");
    fail(t, "fin de ligne attendue, trouvé " + this.describe(t) + " (opérateur ou parenthèse manquant ?)");
  };

  Parser.prototype.parseProgram = function () {
    var body = [];
    while (!this.is("EOF")) {
      if (this.is("NEWLINE")) {
        this.next();
        continue;
      }
      if (this.is("INDENT")) fail(this.peek(), "retrait (indentation) inattendu");
      body.push(this.parseStatement());
    }
    return body;
  };

  Parser.prototype.parseBlock = function (what) {
    this.expectOp(":", "après " + what);
    if (!this.is("NEWLINE")) {
      // Bloc d'une ligne : « if x: return 1 ».
      return [this.parseSimple()];
    }
    this.next();
    if (!this.is("INDENT")) fail(this.peek(), "bloc vide ou non indenté après " + what + " (ajoutez des espaces en début de ligne, ou pass)");
    this.next();
    var body = [];
    while (!this.is("DEDENT") && !this.is("EOF")) {
      if (this.is("NEWLINE")) {
        this.next();
        continue;
      }
      if (this.is("INDENT")) fail(this.peek(), "retrait (indentation) inattendu");
      body.push(this.parseStatement());
    }
    if (this.is("DEDENT")) this.next();
    return body;
  };

  Parser.prototype.parseStatement = function () {
    var t = this.peek();
    if (t.type === "KW") {
      switch (t.value) {
        case "def": return this.parseDef();
        case "if": return this.parseIf();
        case "while": {
          this.next();
          var cond = this.parseExpr();
          return { kind: "While", line: t.line, col: t.col, cond: cond, body: this.parseBlock("while") };
        }
        case "for": return this.parseFor();
        case "elif": case "else": fail(t, "« " + t.value + " » sans « if » correspondant (vérifiez l'indentation)");
      }
    }
    return this.parseSimple();
  };

  Parser.prototype.parseDef = function () {
    var t = this.next();
    var name = this.expectName("après def");
    this.expectOp("(", "après le nom de la fonction");
    var params = [];
    while (!this.isOp(")")) {
      var p = this.expectName("pour un paramètre");
      if (params.indexOf(p.value) >= 0) fail(p, "paramètre « " + p.value + " » en double");
      if (this.isOp("=")) fail(this.peek(), "les valeurs par défaut des paramètres ne sont pas prises en charge");
      params.push(p.value);
      if (!this.isOp(")")) this.expectOp(",", "entre les paramètres");
    }
    this.next();
    if (this.isOp("-")) fail(this.peek(), "les annotations de type ne sont pas prises en charge");
    var body = this.parseBlock("def " + name.value + "(...)");
    return { kind: "Def", line: t.line, col: t.col, name: name.value, nameTok: name, params: params, body: body };
  };

  Parser.prototype.parseIf = function () {
    var t = this.next();
    var cond = this.parseExpr();
    var body = this.parseBlock("if");
    var orelse = null;
    if (this.isKw("elif")) {
      orelse = [this.parseIf()];
    } else if (this.isKw("else")) {
      this.next();
      orelse = this.parseBlock("else");
    }
    return { kind: "If", line: t.line, col: t.col, cond: cond, body: body, orelse: orelse };
  };

  Parser.prototype.parseFor = function () {
    var t = this.next();
    var v = this.expectName("après for");
    if (this.isOp(",")) fail(this.peek(), "for avec plusieurs variables n'est pas pris en charge");
    if (!this.isKw("in")) fail(this.peek(), "« in » attendu après « for " + v.value + " »");
    this.next();
    var iter = this.parseExpr();
    var body = this.parseBlock("for");
    if (this.isKw("else")) fail(this.peek(), "for ... else n'est pas pris en charge");
    return { kind: "For", line: t.line, col: t.col, target: v.value, targetTok: v, iter: iter, body: body };
  };

  var AUG_OPS = { "+=": "+", "-=": "-", "*=": "*", "/=": "/", "//=": "//", "%=": "%", "**=": "**",
                  "&=": "&", "|=": "|", "^=": "^", "<<=": "<<", ">>=": ">>" };

  Parser.prototype.parseSimple = function () {
    var t = this.peek();
    var node;
    if (t.type === "KW") {
      switch (t.value) {
        case "return":
          this.next();
          var value = null;
          if (!this.is("NEWLINE") && !this.is("EOF") && !this.is("DEDENT")) value = this.parseExpr();
          node = { kind: "Return", line: t.line, col: t.col, value: value };
          break;
        case "break": this.next(); node = { kind: "Break", line: t.line, col: t.col }; break;
        case "continue": this.next(); node = { kind: "Continue", line: t.line, col: t.col }; break;
        case "pass": this.next(); node = { kind: "Pass", line: t.line, col: t.col }; break;
        case "global":
          this.next();
          var names = [];
          do {
            if (names.length) this.next();
            var n = this.expectName("après global");
            names.push(n);
          } while (this.isOp(","));
          node = { kind: "Global", line: t.line, col: t.col, names: names };
          break;
        case "def": case "if": case "while": case "for":
          fail(t, "« " + t.value + " » doit commencer une nouvelle ligne");
          break;
        default:
          if (UNSUPPORTED[t.value]) fail(t, UNSUPPORTED[t.value]);
      }
    }
    if (!node) {
      var expr = this.parseExpr();
      if (this.isOp("=")) {
        var targets = [expr];
        var eq;
        while (this.isOp("=")) {
          eq = this.next();
          targets.push(this.parseExpr());
        }
        var val = targets.pop();
        targets.forEach(function (tg) {
          checkTarget(tg);
        });
        if (targets.length > 1) {
          targets.forEach(function (tg) {
            if (tg.kind !== "Name") fail(tg, "affectation en chaîne : seules des variables simples sont acceptées");
          });
        }
        node = { kind: "Assign", line: t.line, col: t.col, targets: targets, value: val };
      } else if (this.is("OP") && AUG_OPS[this.peek().value]) {
        var opTok = this.next();
        checkTarget(expr);
        node = { kind: "AugAssign", line: t.line, col: t.col, target: expr, op: AUG_OPS[opTok.value], value: this.parseExpr() };
      } else {
        node = { kind: "Expr", line: t.line, col: t.col, expr: expr };
      }
    }
    this.expectNewline();
    return node;
  };

  function checkTarget(e) {
    if (e.kind === "Name" || e.kind === "Index") return;
    fail(e, "on ne peut affecter une valeur qu'à une variable ou à un élément de liste (vouliez-vous écrire == ?)");
  }

  // Priorités, de la plus faible à la plus forte :
  // x if c else y, or, and, not, comparaisons, |, ^, &, << >>, + -, * / // %,
  // - + ~ unaires, **, appels / indices.
  Parser.prototype.parseExpr = function () {
    var t = this.peek();
    var e = this.parseOr();
    if (this.isKw("if")) {
      this.next();
      var cond = this.parseOr();
      if (!this.isKw("else")) fail(this.peek(), "« else » attendu dans l'expression « ... if ... else ... »");
      this.next();
      var other = this.parseExpr();
      return { kind: "IfExp", line: t.line, col: t.col, cond: cond, a: e, b: other };
    }
    return e;
  };
  Parser.prototype.parseOr = function () {
    var e = this.parseAnd();
    while (this.isKw("or")) {
      var t = this.next();
      e = { kind: "BoolOp", op: "or", line: t.line, col: t.col, a: e, b: this.parseAnd() };
    }
    return e;
  };
  Parser.prototype.parseAnd = function () {
    var e = this.parseNot();
    while (this.isKw("and")) {
      var t = this.next();
      e = { kind: "BoolOp", op: "and", line: t.line, col: t.col, a: e, b: this.parseNot() };
    }
    return e;
  };
  Parser.prototype.parseNot = function () {
    if (this.isKw("not")) {
      var t = this.next();
      return { kind: "Unary", op: "not", line: t.line, col: t.col, a: this.parseNot() };
    }
    return this.parseCompare();
  };
  var COMPARE = { "==": 1, "!=": 1, "<": 1, "<=": 1, ">": 1, ">=": 1 };
  Parser.prototype.parseCompare = function () {
    var e = this.parseBinary(0);
    if (this.is("OP") && COMPARE[this.peek().value]) {
      var t = this.next();
      e = { kind: "Compare", op: t.value, line: t.line, col: t.col, a: e, b: this.parseBinary(0) };
      if (this.is("OP") && COMPARE[this.peek().value]) {
        fail(this.peek(), "comparaisons enchaînées non prises en charge : écrivez a < b and b < c");
      }
    } else if (this.isKw("in") || this.isKw("is")) {
      fail(this.peek(), this.peek().value === "in" ? "l'opérateur « in » n'est pas pris en charge (hors for)" : UNSUPPORTED.is);
    }
    return e;
  };
  var BINARY_LEVELS = [["|"], ["^"], ["&"], ["<<", ">>"], ["+", "-"], ["*", "/", "//", "%"]];
  Parser.prototype.parseBinary = function (level) {
    if (level >= BINARY_LEVELS.length) return this.parseUnary();
    var e = this.parseBinary(level + 1);
    while (this.is("OP") && BINARY_LEVELS[level].indexOf(this.peek().value) >= 0) {
      var t = this.next();
      e = { kind: "Binary", op: t.value, line: t.line, col: t.col, a: e, b: this.parseBinary(level + 1) };
    }
    return e;
  };
  Parser.prototype.parseUnary = function () {
    if (this.isOp("-") || this.isOp("+") || this.isOp("~")) {
      var t = this.next();
      return { kind: "Unary", op: t.value, line: t.line, col: t.col, a: this.parseUnary() };
    }
    return this.parsePower();
  };
  Parser.prototype.parsePower = function () {
    var e = this.parsePostfix();
    if (this.isOp("**")) {
      var t = this.next();
      // Associatif à droite, et plus prioritaire que le moins unaire à gauche.
      e = { kind: "Binary", op: "**", line: t.line, col: t.col, a: e, b: this.parseUnary() };
    }
    return e;
  };
  Parser.prototype.parseArgs = function () {
    var args = [];
    while (!this.isOp(")")) {
      if (this.is("NAME") && this.peek(1).type === "OP" && this.peek(1).value === "=") {
        fail(this.peek(), "les arguments nommés (nom=valeur) ne sont pas pris en charge");
      }
      args.push(this.parseExpr());
      if (!this.isOp(")")) this.expectOp(",", "entre les arguments");
    }
    this.next();
    return args;
  };
  Parser.prototype.parsePostfix = function () {
    var e = this.parseAtom();
    for (;;) {
      if (this.isOp("(")) {
        var t = this.next();
        e = { kind: "Call", line: t.line, col: t.col, callee: e, args: this.parseArgs() };
      } else if (this.isOp("[")) {
        var b = this.next();
        if (this.isOp(":")) fail(this.peek(), "les tranches [a:b] ne sont pas prises en charge");
        var idx = this.parseExpr();
        if (this.isOp(":")) fail(this.peek(), "les tranches [a:b] ne sont pas prises en charge");
        this.expectOp("]", "pour fermer l'indice");
        e = { kind: "Index", line: b.line, col: b.col, obj: e, index: idx };
      } else if (this.isOp(".")) {
        var d = this.next();
        var m = this.expectName("après le point");
        if (!this.isOp("(")) fail(m, "attribut « ." + m.value + " » inconnu (seules les méthodes .append() et .pop() existent)");
        this.next();
        e = { kind: "Method", line: m.line, col: m.col, obj: e, name: m.value, args: this.parseArgs() };
        void d;
      } else {
        return e;
      }
    }
  };
  Parser.prototype.parseAtom = function () {
    var t = this.next();
    switch (t.type) {
      case "INT": return { kind: "Int", line: t.line, col: t.col, value: t.value };
      case "FLOAT": return { kind: "Float", line: t.line, col: t.col, value: t.value };
      case "STR": {
        var s = t.value;
        while (this.is("STR")) s += this.next().value;  // "a" "b" -> "ab"
        return { kind: "Str", line: t.line, col: t.col, value: s };
      }
      case "NAME": return { kind: "Name", line: t.line, col: t.col, name: t.value };
      case "KW":
        if (t.value === "True" || t.value === "False") return { kind: "Bool", line: t.line, col: t.col, value: t.value === "True" };
        if (t.value === "None") return { kind: "None", line: t.line, col: t.col };
        if (UNSUPPORTED[t.value]) fail(t, UNSUPPORTED[t.value]);
        fail(t, "« " + t.value + " » inattendu ici");
        break;
      case "OP":
        if (t.value === "(") {
          if (this.isOp(")")) fail(t, "les tuples ne sont pas pris en charge");
          var e = this.parseExpr();
          if (this.isOp(",")) fail(this.peek(), "les tuples ne sont pas pris en charge (utilisez une liste [a, b])");
          this.expectOp(")", "pour fermer la parenthèse");
          return e;
        }
        if (t.value === "[") {
          var items = [];
          while (!this.isOp("]")) {
            items.push(this.parseExpr());
            if (this.isKw("for")) fail(this.peek(), "les listes en compréhension [... for ...] ne sont pas prises en charge");
            if (!this.isOp("]")) this.expectOp(",", "entre les éléments de la liste");
          }
          this.next();
          return { kind: "List", line: t.line, col: t.col, items: items };
        }
        break;
      case "NEWLINE": case "EOF": case "DEDENT":
        fail(t, "expression incomplète : il manque une valeur avant la fin de la ligne");
        break;
      case "INDENT":
        fail(t, "retrait (indentation) inattendu");
        break;
    }
    fail(t, "valeur attendue, trouvé " + this.describe(t));
  };

  // --- Génération du bytecode -----------------------------------------------

  function Emitter() {
    this.code = [];
    this.lines = [];  // [pc, ligne]
    this.lastLine = -1;
  }
  Emitter.prototype.setLine = function (line) {
    if (line === this.lastLine) return;
    var pc = this.code.length;
    if (this.lines.length && this.lines[this.lines.length - 1][0] === pc) {
      this.lines[this.lines.length - 1][1] = line;
    } else {
      this.lines.push([pc, line]);
    }
    this.lastLine = line;
  };
  Emitter.prototype.op = function (op) {
    this.code.push(op);
  };
  Emitter.prototype.u8 = function (v) {
    this.code.push(v & 0xff);
  };
  Emitter.prototype.u16 = function (v) {
    this.code.push(v & 0xff, (v >> 8) & 0xff);
  };
  Emitter.prototype.i32 = function (v) {
    this.code.push(v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, (v >>> 24) & 0xff);
  };
  Emitter.prototype.f32 = function (v) {
    var b = new Uint8Array(new Float32Array([v]).buffer);
    this.code.push(b[0], b[1], b[2], b[3]);
  };
  // Saut vers une cible connue plus tard : renvoie la position à corriger.
  Emitter.prototype.jump = function (op) {
    this.code.push(op, 0, 0);
    return this.code.length - 2;
  };
  Emitter.prototype.patch = function (at, target) {
    this.code[at] = target & 0xff;
    this.code[at + 1] = (target >> 8) & 0xff;
  };
  Emitter.prototype.here = function () {
    return this.code.length;
  };

  function utf8(s) {
    if (typeof TextEncoder !== "undefined") return Array.from(new TextEncoder().encode(s));
    return Array.from(Buffer.from(s, "utf8"));
  }

  // Noms affectés (cibles d'affectation et de for) dans une liste d'instructions,
  // sans entrer dans les def.
  function collectAssigned(body, out, globalsOut) {
    body.forEach(function walk(s) {
      switch (s.kind) {
        case "Assign":
          s.targets.forEach(function (t) {
            if (t.kind === "Name") out.push(t);
          });
          break;
        case "AugAssign":
          if (s.target.kind === "Name") out.push(s.target);
          break;
        case "For":
          out.push({ name: s.target, line: s.targetTok.line, col: s.targetTok.col });
          s.body.forEach(walk);
          break;
        case "If":
          s.body.forEach(walk);
          if (s.orelse) s.orelse.forEach(walk);
          break;
        case "While":
          s.body.forEach(walk);
          break;
        case "Global":
          if (globalsOut) s.names.forEach(function (n) { globalsOut.push(n); });
          break;
      }
    });
  }

  function Compiler(program) {
    this.program = program;
    this.em = new Emitter();
    this.strings = [];
    this.stringIndex = Object.create(null);
    this.globals = Object.create(null);
    this.globalNames = [];
    this.functions = Object.create(null);  // nom -> { index, params, node }
    this.functionList = [];  // [{ name, start, nParams, nLocals }]
    this.hiddenCount = 0;
  }

  Compiler.prototype.stringConst = function (s, node) {
    if (s in this.stringIndex) return this.stringIndex[s];
    if (this.strings.length >= MAX_STRINGS) fail(node, "trop de textes différents dans le programme");
    var bytes = utf8(s);
    if (bytes.length > 4000) fail(node, "texte trop long (4000 octets au maximum)");
    this.stringIndex[s] = this.strings.length;
    this.strings.push(bytes);
    return this.strings.length - 1;
  };

  Compiler.prototype.addGlobal = function (name, node) {
    if (name in this.globals) return this.globals[name];
    if (this.globalNames.length >= MAX_GLOBALS) fail(node, "trop de variables globales (" + MAX_GLOBALS + " au maximum)");
    this.globals[name] = this.globalNames.length;
    this.globalNames.push(name);
    return this.globals[name];
  };

  Compiler.prototype.checkUserName = function (name, node, what) {
    if (BUILTIN_BY_NAME[name] && name[0] !== "$") fail(node, "« " + name + " » est une fonction intégrée : choisissez un autre nom" + (what ? " de " + what : ""));
    if (name in CONSTANTS || name in FLOAT_CONSTANTS || name in THEME_CONSTANTS) fail(node, "« " + name + " » est une constante intégrée : choisissez un autre nom");
    if (name === "range") fail(node, "« range » est réservé à for : choisissez un autre nom");
  };

  Compiler.prototype.compile = function () {
    var self = this;
    var program = this.program;

    // 1. Fonctions (au niveau principal uniquement).
    program.forEach(function (s) {
      if (s.kind !== "Def") return;
      self.checkUserName(s.name, s.nameTok, "fonction");
      if (self.functions[s.name]) fail(s.nameTok, "la fonction « " + s.name + " » est définie deux fois");
      if (s.params.length > MAX_ARGS) fail(s, "trop de paramètres (" + MAX_ARGS + " au maximum)");
      if (self.functionList.length + 1 >= MAX_FUNCTIONS) fail(s, "trop de fonctions");
      self.functions[s.name] = { index: self.functionList.length + 1, params: s.params, node: s };
      self.functionList.push(null);
    });
    var update = this.functions.update, onBack = this.functions.on_back;
    if (update && update.params.length > 1) fail(update.node, "update doit avoir au plus un paramètre : def update(dt):");
    if (onBack && onBack.params.length > 0) fail(onBack.node, "on_back ne prend pas de paramètre : def on_back():");

    // 2. Variables globales : affectées au niveau principal ou déclarées global.
    var assigned = [], declared = [];
    collectAssigned(program, assigned, null);
    program.forEach(function (s) {
      if (s.kind === "Def") collectAssigned(s.body, [], declared);
      if (s.kind === "Global") fail(s, "global ne s'utilise qu'à l'intérieur d'une fonction");
    });
    assigned.concat(declared).forEach(function (n) {
      var name = n.name !== undefined ? n.name : n.value;
      if (self.functions[name]) fail(n, "« " + name + " » est déjà le nom d'une fonction");
      self.checkUserName(name, n);
      self.addGlobal(name, n);
    });

    // 3. Code : le programme principal (fonction 0), puis chaque fonction.
    this.functionList.unshift(null);
    this.compileFunction(0, "", [], program, true);
    program.forEach(function (s) {
      if (s.kind === "Def") self.compileFunction(self.functions[s.name].index, s.name, s.params, s.body, false, s);
    });
    if (this.em.here() > MAX_CODE) fail(null, "programme trop long (64 Ko de bytecode au maximum)");
    return this.assemble(update ? update.index : 0xffff, onBack ? onBack.index : 0xffff);
  };

  Compiler.prototype.compileFunction = function (index, name, params, body, isModule, node) {
    var self = this;
    var scope = {
      isModule: isModule,
      locals: Object.create(null),
      nLocals: 0,
      maxLocals: 0,
      globals: Object.create(null),
      loops: [],
      node: node,
    };
    if (!isModule) {
      var globalsDecl = [];
      var assigned = [];
      collectAssigned(body, assigned, globalsDecl);
      globalsDecl.forEach(function (n) {
        if (params.indexOf(n.value) >= 0) fail(n, "« " + n.value + " » est un paramètre, il ne peut pas être déclaré global");
        scope.globals[n.value] = true;
      });
      params.forEach(function (p) {
        self.checkUserName(p, node, "paramètre");
        if (self.functions[p]) fail(node, "le paramètre « " + p + " » porte le nom d'une fonction");
        scope.locals[p] = scope.nLocals++;
      });
      assigned.forEach(function (n) {
        if (scope.globals[n.name] || n.name in scope.locals) return;
        self.checkUserName(n.name, n);
        if (self.functions[n.name]) fail(n, "« " + n.name + " » est déjà le nom d'une fonction");
        if (scope.nLocals >= MAX_LOCALS) fail(n, "trop de variables locales (" + MAX_LOCALS + " au maximum)");
        scope.locals[n.name] = scope.nLocals++;
      });
      scope.maxLocals = scope.nLocals;
    }
    this.scope = scope;
    var start = this.em.here();
    this.em.lastLine = -1;
    this.em.setLine(node ? node.line : (body.length ? body[0].line : 1));
    this.block(body);
    this.em.op(OP.RETURN_NONE);
    this.functionList[index] = {
      name: name,
      start: start,
      nParams: params.length,
      nLocals: scope.maxLocals,
    };
  };

  // Variable cachée (compteurs de for) : locale, ou globale au niveau principal.
  Compiler.prototype.hidden = function (node) {
    var s = this.scope;
    if (s.isModule) {
      return { global: true, index: this.addGlobal("$" + this.hiddenCount++, node) };
    }
    if (s.nLocals >= MAX_LOCALS) fail(node, "trop de variables locales (" + MAX_LOCALS + " au maximum)");
    var i = s.nLocals++;
    s.maxLocals = Math.max(s.maxLocals, s.nLocals);
    return { global: false, index: i };
  };
  Compiler.prototype.releaseHidden = function (h) {
    if (!h.global) this.scope.nLocals--;
  };
  Compiler.prototype.loadVar = function (v) {
    this.em.op(v.global ? OP.LOAD_GLOBAL : OP.LOAD_LOCAL);
    this.em.u8(v.index);
  };
  Compiler.prototype.storeVar = function (v) {
    this.em.op(v.global ? OP.STORE_GLOBAL : OP.STORE_LOCAL);
    this.em.u8(v.index);
  };

  Compiler.prototype.resolve = function (name, node, forStore) {
    var s = this.scope;
    if (!s.isModule) {
      if (name in s.locals && !s.globals[name]) return { global: false, index: s.locals[name] };
    }
    if (name in this.globals) return { global: true, index: this.globals[name] };
    if (forStore) fail(node, "impossible d'affecter « " + name + " »");
    if (this.functions[name]) fail(node, "« " + name + " » est une fonction : appelez-la avec " + name + "(...)");
    if (BUILTIN_BY_NAME[name] && name[0] !== "$") fail(node, "« " + name + " » est une fonction intégrée : appelez-la avec " + name + "(...)");
    if (name === "range") fail(node, "range() ne s'utilise que dans for i in range(...)");
    var lower = name.toLowerCase();
    if (lower === "true" || lower === "false" || lower === "none") {
      fail(node, "nom inconnu « " + name + " » (écrivez " + lower[0].toUpperCase() + lower.slice(1) + ")");
    }
    fail(node, "nom inconnu « " + name + " » (variable jamais affectée ?)");
  };

  Compiler.prototype.block = function (body) {
    for (var i = 0; i < body.length; i++) this.statement(body[i]);
  };

  Compiler.prototype.statement = function (s) {
    var em = this.em;
    em.setLine(s.line);
    switch (s.kind) {
      case "Expr":
        this.expr(s.expr);
        em.op(OP.POP);
        break;
      case "Assign": {
        var target = s.targets[0];
        if (s.targets.length === 1 && target.kind === "Index") {
          this.expr(target.obj);
          this.expr(target.index);
          this.expr(s.value);
          em.setLine(s.line);
          em.op(OP.INDEX_SET);
          break;
        }
        this.expr(s.value);
        for (var k = 0; k < s.targets.length; k++) {
          if (k < s.targets.length - 1) em.op(OP.DUP);
          this.storeVar(this.resolve(s.targets[k].name, s.targets[k], true));
        }
        break;
      }
      case "AugAssign": {
        var t = s.target;
        if (t.kind === "Name") {
          var v = this.resolve(t.name, t, true);
          this.loadVar(v);
          this.expr(s.value);
          em.setLine(s.line);
          this.binaryOp(s.op, s);
          this.storeVar(v);
        } else {
          this.expr(t.obj);
          this.expr(t.index);
          em.op(OP.DUP2);
          em.op(OP.INDEX_GET);
          this.expr(s.value);
          em.setLine(s.line);
          this.binaryOp(s.op, s);
          em.op(OP.INDEX_SET);
        }
        break;
      }
      case "If": {
        this.expr(s.cond);
        var jElse = em.jump(OP.JUMP_IF_FALSE);
        this.block(s.body);
        if (s.orelse) {
          var jEnd = em.jump(OP.JUMP);
          em.patch(jElse, em.here());
          this.block(s.orelse);
          em.patch(jEnd, em.here());
        } else {
          em.patch(jElse, em.here());
        }
        break;
      }
      case "While": {
        var top = em.here();
        this.expr(s.cond);
        var jOut = em.jump(OP.JUMP_IF_FALSE);
        var loop = { breaks: [], continues: [] };
        this.scope.loops.push(loop);
        this.block(s.body);
        this.scope.loops.pop();
        em.setLine(s.line);
        var j = em.jump(OP.JUMP);
        em.patch(j, top);
        loop.continues.forEach(function (at) { em.patch(at, top); });
        em.patch(jOut, em.here());
        loop.breaks.forEach(function (at) { em.patch(at, em.here()); });
        break;
      }
      case "For":
        this.forStatement(s);
        break;
      case "Return":
        if (this.scope.isModule) fail(s, "return en dehors d'une fonction");
        if (s.value) {
          this.expr(s.value);
          em.op(OP.RETURN);
        } else {
          em.op(OP.RETURN_NONE);
        }
        break;
      case "Break":
      case "Continue": {
        var loops = this.scope.loops;
        if (!loops.length) fail(s, (s.kind === "Break" ? "break" : "continue") + " en dehors d'une boucle");
        var at = em.jump(OP.JUMP);
        (s.kind === "Break" ? loops[loops.length - 1].breaks : loops[loops.length - 1].continues).push(at);
        break;
      }
      case "Pass":
        break;
      case "Global":
        break;  // traité à l'analyse des variables
      case "Def":
        if (!this.scope.isModule) fail(s, "les fonctions imbriquées ne sont pas prises en charge : définissez « " + s.name + " » au niveau principal");
        break;  // compilée à part
      default:
        fail(s, "instruction inattendue");
    }
  };

  // for v in range(a, b, pas) : compteur caché c, borne et pas cachés ;
  // v reçoit c à chaque tour (le modifier dans la boucle n'a pas d'effet sur
  // la suite, comme en Python).
  // for v in liste_ou_texte : indice caché.
  Compiler.prototype.forStatement = function (s) {
    var em = this.em;
    if (!this.scope.isModule && this.functions[s.target]) fail(s.targetTok, "« " + s.target + " » est déjà le nom d'une fonction");
    var target = this.resolve(s.target, s.targetTok, true);
    var loop = { breaks: [], continues: [] };
    var top, jOut, cont, hiddenVars;
    var it = s.iter;
    if (it.kind === "Call" && it.callee.kind === "Name" && it.callee.name === "range") {
      var args = it.args;
      if (args.length < 1 || args.length > 3) fail(it, "range attend 1 à 3 arguments : range(fin), range(début, fin) ou range(début, fin, pas)");
      var counter = this.hidden(s), end = this.hidden(s), step = this.hidden(s);
      hiddenVars = [step, end, counter];
      if (args.length === 1) {
        em.op(OP.PUSH_INT8);
        em.u8(0);
      } else {
        this.expr(args[0]);
      }
      this.storeVar(counter);
      this.expr(args.length === 1 ? args[0] : args[1]);
      this.storeVar(end);
      if (args.length === 3) this.expr(args[2]);
      else {
        em.op(OP.PUSH_INT8);
        em.u8(1);
      }
      this.storeVar(step);
      em.setLine(s.line);
      top = em.here();
      this.loadVar(counter);
      this.loadVar(end);
      this.loadVar(step);
      em.op(OP.RANGE_TEST);
      jOut = em.jump(OP.JUMP_IF_FALSE);
      this.loadVar(counter);
      this.storeVar(target);
      this.scope.loops.push(loop);
      this.block(s.body);
      this.scope.loops.pop();
      em.setLine(s.line);
      cont = em.here();
      this.loadVar(counter);
      this.loadVar(step);
      em.op(OP.ADD);
      this.storeVar(counter);
    } else {
      var seq = this.hidden(s), index = this.hidden(s);
      hiddenVars = [index, seq];
      this.expr(it);
      this.storeVar(seq);
      em.op(OP.PUSH_INT8);
      em.u8(0);
      this.storeVar(index);
      em.setLine(s.line);
      top = em.here();
      this.loadVar(index);
      this.loadVar(seq);
      em.op(OP.CALL_BUILTIN);
      em.u8(BUILTIN_BY_NAME.len.id);
      em.u8(1);
      em.op(OP.LT);
      jOut = em.jump(OP.JUMP_IF_FALSE);
      this.loadVar(seq);
      this.loadVar(index);
      em.op(OP.INDEX_GET);
      this.storeVar(target);
      this.scope.loops.push(loop);
      this.block(s.body);
      this.scope.loops.pop();
      em.setLine(s.line);
      cont = em.here();
      this.loadVar(index);
      em.op(OP.PUSH_INT8);
      em.u8(1);
      em.op(OP.ADD);
      this.storeVar(index);
    }
    var j = em.jump(OP.JUMP);
    em.patch(j, top);
    em.patch(jOut, em.here());
    loop.continues.forEach(function (at) { em.patch(at, cont); });
    loop.breaks.forEach(function (at) { em.patch(at, em.here()); });
    for (var h = 0; h < hiddenVars.length; h++) this.releaseHidden(hiddenVars[h]);
  };

  var BINARY_OPS = {
    "+": OP.ADD, "-": OP.SUB, "*": OP.MUL, "/": OP.DIV, "//": OP.FLOORDIV, "%": OP.MOD, "**": OP.POW,
    "&": OP.BAND, "|": OP.BOR, "^": OP.BXOR, "<<": OP.SHL, ">>": OP.SHR,
    "==": OP.EQ, "!=": OP.NE, "<": OP.LT, "<=": OP.LE, ">": OP.GT, ">=": OP.GE,
  };
  Compiler.prototype.binaryOp = function (op, node) {
    if (!(op in BINARY_OPS)) fail(node, "opérateur inconnu " + op);
    this.em.op(BINARY_OPS[op]);
  };

  Compiler.prototype.pushInt = function (v) {
    if (v >= -128 && v <= 127) {
      this.em.op(OP.PUSH_INT8);
      this.em.u8(v);
    } else {
      this.em.op(OP.PUSH_INT32);
      this.em.i32(v);
    }
  };

  Compiler.prototype.callBuiltin = function (name, argc, node) {
    var b = BUILTIN_BY_NAME[name];
    if (argc < b.min || argc > b.max) {
      var shown = name[0] === "$" ? "." + name.slice(1) : name;
      var expected = b.min === b.max ? b.min + " argument" + (b.min > 1 ? "s" : "")
        : "de " + b.min + " à " + b.max + " arguments";
      fail(node, shown + "() attend " + expected + ", " + argc + " donné" + (argc > 1 ? "s" : ""));
    }
    if (name === "random" && argc === 1) fail(node, "random() attend 0 argument (décimal entre 0 et 1) ou 2 : random(a, b)");
    this.em.op(OP.CALL_BUILTIN);
    this.em.u8(b.id);
    this.em.u8(argc);
  };

  Compiler.prototype.expr = function (e) {
    var em = this.em, self = this;
    switch (e.kind) {
      case "Int":
        this.pushInt(e.value);
        break;
      case "Float":
        em.op(OP.PUSH_FLOAT);
        em.f32(e.value);
        break;
      case "Str":
        em.op(OP.PUSH_STR);
        em.u16(this.stringConst(e.value, e));
        break;
      case "Bool":
        em.op(e.value ? OP.PUSH_TRUE : OP.PUSH_FALSE);
        break;
      case "None":
        em.op(OP.PUSH_NONE);
        break;
      case "Name":
        if (!this.scope.isModule && e.name in this.scope.locals && !this.scope.globals[e.name]) {
          this.loadVar({ global: false, index: this.scope.locals[e.name] });
        } else if (e.name in this.globals) {
          this.loadVar({ global: true, index: this.globals[e.name] });
        } else if (e.name in CONSTANTS) {
          this.pushInt(CONSTANTS[e.name]);
        } else if (e.name in FLOAT_CONSTANTS) {
          em.op(OP.PUSH_FLOAT);
          em.f32(FLOAT_CONSTANTS[e.name]);
        } else if (e.name in THEME_CONSTANTS) {
          em.setLine(e.line);
          this.callBuiltin(THEME_CONSTANTS[e.name], 0, e);
        } else {
          this.resolve(e.name, e, false);
        }
        break;
      case "List":
        if (e.items.length > MAX_LIST_LITERAL) fail(e, "liste écrite trop longue (" + MAX_LIST_LITERAL + " éléments au maximum ; utilisez append)");
        e.items.forEach(function (it) { self.expr(it); });
        em.setLine(e.line);
        em.op(OP.BUILD_LIST);
        em.u8(e.items.length);
        break;
      case "Index":
        this.expr(e.obj);
        this.expr(e.index);
        em.setLine(e.line);
        em.op(OP.INDEX_GET);
        break;
      case "Unary":
        if (e.op === "-" && (e.a.kind === "Int" || e.a.kind === "Float")) {
          if (e.a.kind === "Int") this.pushInt((-e.a.value) | 0);
          else {
            em.op(OP.PUSH_FLOAT);
            em.f32(-e.a.value);
          }
          break;
        }
        this.expr(e.a);
        em.setLine(e.line);
        if (e.op === "-") em.op(OP.NEG);
        else if (e.op === "not") em.op(OP.NOT);
        else if (e.op === "~") em.op(OP.BNOT);
        else {
          // + unaire : vérifie seulement que c'est un nombre (0 + x).
          this.pushInt(0);
          em.op(OP.ADD);
        }
        break;
      case "Binary":
      case "Compare":
        this.expr(e.a);
        this.expr(e.b);
        em.setLine(e.line);
        this.binaryOp(e.op, e);
        break;
      case "BoolOp": {
        this.expr(e.a);
        var j = em.jump(e.op === "and" ? OP.JUMP_IF_FALSE_OR_POP : OP.JUMP_IF_TRUE_OR_POP);
        this.expr(e.b);
        em.patch(j, em.here());
        break;
      }
      case "IfExp": {
        this.expr(e.cond);
        var jElse = em.jump(OP.JUMP_IF_FALSE);
        this.expr(e.a);
        var jEnd = em.jump(OP.JUMP);
        em.patch(jElse, em.here());
        this.expr(e.b);
        em.patch(jEnd, em.here());
        break;
      }
      case "Method": {
        var m = METHODS[e.name];
        if (!m) fail(e, "méthode « ." + e.name + "() » inconnue (seules .append() et .pop() existent)");
        if (e.args.length + 1 > MAX_ARGS) fail(e, "trop d'arguments");
        this.expr(e.obj);
        e.args.forEach(function (a) { self.expr(a); });
        em.setLine(e.line);
        this.callBuiltin(m, e.args.length + 1, e);
        break;
      }
      case "Call": {
        if (e.callee.kind !== "Name") fail(e, "seul un nom de fonction peut être appelé");
        var name = e.callee.name;
        if (e.args.length > MAX_ARGS) fail(e, "trop d'arguments (" + MAX_ARGS + " au maximum)");
        var fn = this.functions[name];
        var isLocal = !this.scope.isModule && name in this.scope.locals;
        if (fn && !isLocal) {
          if (e.args.length !== fn.params.length) {
            fail(e, name + "() attend " + fn.params.length + " argument" + (fn.params.length > 1 ? "s" : "") + ", " + e.args.length + " donné" + (e.args.length > 1 ? "s" : ""));
          }
          e.args.forEach(function (a) { self.expr(a); });
          em.setLine(e.line);
          em.op(OP.CALL);
          em.u16(fn.index);
          em.u8(e.args.length);
        } else if (BUILTIN_BY_NAME[name] && name[0] !== "$") {
          e.args.forEach(function (a) { self.expr(a); });
          em.setLine(e.line);
          this.callBuiltin(name, e.args.length, e);
        } else if (name === "range") {
          fail(e, "range() ne s'utilise que dans for i in range(...)");
        } else if (name === "print") {
          fail(e, "print() n'existe pas sur l'écran de LiteWorks : utilisez text(...) dans update");
        } else if (name in this.globals || isLocal) {
          fail(e, "« " + name + " » est une variable, pas une fonction");
        } else {
          fail(e, "fonction inconnue « " + name + " »");
        }
        break;
      }
      default:
        fail(e, "expression inattendue");
    }
  };

  // Assemble le fichier LSB1 (voir docs/litescript.md).
  Compiler.prototype.assemble = function (updateIndex, onBackIndex) {
    var self = this;
    var globalNameIdx = this.globalNames.map(function (n) {
      return self.stringConst(n[0] === "$" ? "" : n, null);
    });
    var functionNameIdx = this.functionList.map(function (f) {
      return self.stringConst(f.name, null);
    });
    var HEADER = 48;
    function align(n) { return (n + 3) & ~3; }
    var nF = this.functionList.length, nS = this.strings.length, nG = this.globalNames.length;
    var offFunctions = HEADER;
    var offStrings = align(offFunctions + nF * 8);
    var offNames = align(offStrings + nS * 4);
    var offStringData = align(offNames + nG * 2);
    var stringOffsets = [], cursor = offStringData;
    this.strings.forEach(function (b) {
      stringOffsets.push(cursor);
      cursor += 2 + b.length;
    });
    var offCode = align(cursor);
    var code = this.em.code;
    var offLines = align(offCode + code.length);
    var lines = this.em.lines;
    var total = align(offLines + lines.length * 4);

    var out = new Uint8Array(total);
    var dv = new DataView(out.buffer);
    out.set([0x4c, 0x53, 0x42, 0x31], 0);  // "LSB1"
    dv.setUint16(4, FORMAT_VERSION, true);
    dv.setUint16(6, 0, true);
    dv.setUint16(8, nG, true);
    dv.setUint16(10, nF, true);
    dv.setUint16(12, nS, true);
    dv.setUint16(14, updateIndex, true);
    dv.setUint16(16, onBackIndex, true);
    dv.setUint16(18, 0, true);
    dv.setUint32(20, offFunctions, true);
    dv.setUint32(24, offStrings, true);
    dv.setUint32(28, offNames, true);
    dv.setUint32(32, offCode, true);
    dv.setUint32(36, code.length, true);
    dv.setUint32(40, offLines, true);
    dv.setUint32(44, lines.length, true);
    this.functionList.forEach(function (f, i) {
      var o = offFunctions + i * 8;
      dv.setUint32(o, f.start, true);
      dv.setUint8(o + 4, f.nParams);
      dv.setUint8(o + 5, f.nLocals);
      dv.setUint16(o + 6, functionNameIdx[i], true);
    });
    this.strings.forEach(function (b, i) {
      dv.setUint32(offStrings + i * 4, stringOffsets[i], true);
      dv.setUint16(stringOffsets[i], b.length, true);
      out.set(b, stringOffsets[i] + 2);
    });
    globalNameIdx.forEach(function (s, i) {
      dv.setUint16(offNames + i * 2, s, true);
    });
    out.set(code, offCode);
    lines.forEach(function (l, i) {
      dv.setUint16(offLines + i * 4, l[0], true);
      dv.setUint16(offLines + i * 4 + 2, Math.min(l[1], 0xffff), true);
    });
    return out;
  };

  function compile(source) {
    if (typeof source !== "string") {
      return { ok: false, bytecode: null, errors: [{ line: 1, column: 1, message: "le programme doit être un texte" }] };
    }
    try {
      var tokens = tokenize(source);
      var program = new Parser(tokens).parseProgram();
      var bytecode = new Compiler(program).compile();
      return { ok: true, bytecode: bytecode, errors: [] };
    } catch (e) {
      if (e instanceof CompileError) {
        return { ok: false, bytecode: null, errors: [{ line: e.line, column: e.column, message: e.message }] };
      }
      if (e instanceof RangeError) {
        return { ok: false, bytecode: null, errors: [{ line: 1, column: 1, message: "programme trop imbriqué" }] };
      }
      throw e;
    }
  }

  return {
    version: VERSION,
    formatVersion: FORMAT_VERSION,
    compile: compile,
    // Pour les outils (éditeur du site, tests).
    builtins: BUILTINS.filter(function (b) { return b[0][0] !== "$"; }).map(function (b) { return b[0]; }),
    constants: Object.keys(CONSTANTS).concat(Object.keys(FLOAT_CONSTANTS), Object.keys(THEME_CONSTANTS)),
    // Pour les tests (cohérence avec src/script/bytecode.h).
    _internals: { OP: OP, BUILTINS: BUILTINS },
  };
});
