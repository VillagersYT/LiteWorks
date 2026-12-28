// Aperçu d'un thème « comme sur la calculatrice » (320x240).
// Le fond (image compressée BC1 voilée ou dégradé tramé) est calculé
// exactement comme en C (Image565) ; le verre dépoli, les tuiles et les polices
// sont approchés. La compression d'une nouvelle image prend ~0,5 s : en
// attendant, l'aperçu principal (options.exact) montre l'image non compressée.
"use strict";

LW.Preview = (function () {
  const W = 320, H = 240;
  const FONTS = {
    lisse: (px, weight = 600) => `${weight} ${px}px "Segoe UI", system-ui, -apple-system, Roboto, sans-serif`,
    pixel: (px, weight = 700) => `${weight} ${Math.round(px * 0.95)}px "Courier New", ui-monospace, monospace`,
    points: (px, weight = 500) => `${weight} ${Math.round(px * 0.95)}px "Lucida Console", ui-monospace, monospace`,
  };
  const bgCache = new WeakMap();
  const pending = new WeakSet();
  let gradientCache = new Map();

  const rgba = (hex, a = 1) => {
    const [r, g, b] = LW.hexToRgb(hex);
    return `rgba(${r},${g},${b},${a})`;
  };

  // Fond 320x240 (canvas) : image voilée ou dégradé, au bit près.
  function backgroundCanvas(values, pixels, compressed) {
    const top = LW.hexToInt(values.fond_haut || ThemeIni.DEFAULTS.fond_haut);
    const bottom = LW.hexToInt(values.fond_bas || ThemeIni.DEFAULTS.fond_bas);
    const dim = ThemeIni.int(values.voile, 0, 0, 100);
    const key = `${top}/${bottom}/${pixels ? dim : "g"}/${compressed ? "bc1" : "brut"}`;
    let perImage = pixels ? bgCache.get(pixels) : gradientCache;
    if (!perImage) bgCache.set(pixels, (perImage = new Map()));
    if (perImage.has(key)) return perImage.get(key);
    if (perImage.size > 6) perImage.clear();
    let px565;
    if (pixels) {
      if (compressed) px565 = Image565.decodeBc1(compressed, dim > 0 ? { top, bottom, dim } : null);
      else px565 = dim > 0 ? Image565.bakeVeil(pixels, top, bottom, dim) : pixels;
    } else {
      px565 = new Uint8Array(W * H * 2);
      for (let y = 0; y < H; y++) {
        const pat = Image565.gradientPattern(top, bottom, y, H - 1, y);
        for (let x = 0; x < W; x++) {
          const v = pat[x & 3], o = (y * W + x) * 2;
          px565[o] = v & 0xff;
          px565[o + 1] = v >> 8;
        }
      }
    }
    const c = document.createElement("canvas");
    c.width = W;
    c.height = H;
    const ctx = c.getContext("2d");
    const img = ctx.createImageData(W, H);
    Image565.rgb565ToRgba(px565, img.data);
    ctx.putImageData(img, 0, 0);
    perImage.set(key, c);
    return c;
  }

  // Verre dépoli : fond réduit, flouté, agrandi, teinté.
  function glassCanvas(bg, values) {
    const blur = ThemeIni.int(values.flou, 3, 0, 8);
    const opacity = ThemeIni.int(values.verre_opacite, 55, 0, 100) / 100;
    const tint = values.verre_teinte || values.surface || ThemeIni.DEFAULTS.surface;
    const g = document.createElement("canvas");
    g.width = W;
    g.height = H;
    const ctx = g.getContext("2d");
    if (blur > 0) {
      const s = document.createElement("canvas");
      s.width = 64;
      s.height = 48;
      const sc = s.getContext("2d");
      sc.imageSmoothingQuality = "high";
      sc.filter = `blur(${(blur * 0.55).toFixed(2)}px)`;
      sc.drawImage(bg, -6, -6, 76, 60);
      ctx.imageSmoothingEnabled = true;
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(s, 0, 0, W, H);
    } else {
      ctx.drawImage(bg, 0, 0);
    }
    ctx.fillStyle = rgba(tint, opacity);
    ctx.fillRect(0, 0, W, H);
    return g;
  }

  function roundRect(ctx, x, y, w, h, r) {
    r = Math.max(0, Math.min(r, w / 2, h / 2));
    ctx.beginPath();
    ctx.moveTo(x + r, y);
    ctx.arcTo(x + w, y, x + w, y + h, r);
    ctx.arcTo(x + w, y + h, x, y + h, r);
    ctx.arcTo(x, y + h, x, y, r);
    ctx.arcTo(x, y, x + w, y, r);
    ctx.closePath();
  }

  function panel(ctx, glass, x, y, w, h, r) {
    ctx.save();
    roundRect(ctx, x, y, w, h, r);
    ctx.clip();
    ctx.drawImage(glass, 0, 0);
    const hl = ctx.createLinearGradient(0, y, 0, y + h);
    hl.addColorStop(0, "rgba(255,255,255,0.07)");
    hl.addColorStop(1, "rgba(255,255,255,0)");
    ctx.fillStyle = hl;
    ctx.fillRect(x, y, w, h);
    ctx.restore();
    roundRect(ctx, x + 0.5, y + 0.5, w - 1, h - 1, r);
    ctx.strokeStyle = "rgba(255,255,255,0.16)";
    ctx.lineWidth = 1;
    ctx.stroke();
  }

  function text(ctx, s, x, y, opts) {
    const { size, color, font, align = "left", shadow, weight } = opts;
    ctx.font = (FONTS[font] || FONTS.lisse)(size, weight);
    ctx.textAlign = align;
    ctx.textBaseline = "alphabetic";
    if (shadow) {
      ctx.fillStyle = "rgba(0,0,0,0.55)";
      ctx.fillText(s, x + 1, y + 1);
    }
    ctx.fillStyle = color;
    ctx.fillText(s, x, y);
  }

  function clockIcon(ctx, cx, cy, r, color) {
    ctx.strokeStyle = color;
    ctx.lineWidth = r * 0.16;
    ctx.lineCap = "round";
    ctx.beginPath();
    ctx.arc(cx, cy, r, 0, Math.PI * 2);
    ctx.stroke();
    ctx.beginPath();
    ctx.moveTo(cx, cy - r * 0.55);
    ctx.lineTo(cx, cy);
    ctx.lineTo(cx + r * 0.42, cy + r * 0.2);
    ctx.stroke();
  }

  function snakeIcon(ctx, cx, cy, s, color) {
    ctx.strokeStyle = color;
    ctx.lineWidth = s * 0.2;
    ctx.lineCap = "round";
    ctx.lineJoin = "round";
    ctx.beginPath();
    ctx.moveTo(cx - s * 0.7, cy + s * 0.3);
    ctx.quadraticCurveTo(cx - s * 0.35, cy - s * 0.5, cx, cy);
    ctx.quadraticCurveTo(cx + s * 0.35, cy + s * 0.5, cx + s * 0.7, cy - s * 0.3);
    ctx.stroke();
  }

  // Image compressée telle qu'installée (Lwpk.compressImage, mémorisée) ; si
  // elle n'est pas encore prête : null, et compression lancée en différé (si
  // ce canvas montre toujours la même image) puis nouvel aperçu.
  function compressedFor(pixels, canvas, redraw) {
    if (!pixels) return null;
    const ready = Lwpk.compressedImage(pixels);
    if (ready || pending.has(pixels)) return ready;
    pending.add(pixels);
    setTimeout(() => {
      if (canvas._lwPixels !== pixels) {
        pending.delete(pixels);
        return;
      }
      Lwpk.compressImage(pixels);
      if (canvas._lwPixels === pixels) redraw();
    }, 250);
    return null;
  }

  // options.exact : image compressée comme sur la calculatrice (aperçu
  // principal) ; sinon (miniatures), seulement si elle est déjà prête.
  function render(canvas, theme, view = "accueil", options = {}) {
    const v = Object.assign({}, ThemeIni.DEFAULTS, theme.values || {});
    const ctx = canvas.getContext("2d");
    const pixels = theme.pixels || null;
    canvas._lwPixels = pixels;
    const compressed = options.exact
      ? compressedFor(pixels, canvas, () => render(canvas, theme, view, options))
      : pixels && Lwpk.compressedImage(pixels);
    const bg = backgroundCanvas(v, pixels, compressed);
    const glass = glassCanvas(bg, v);
    const r = ThemeIni.int(v.arrondi, 12, 0, 24);
    const font = (v.police || "lisse").toLowerCase();
    const shadow = ThemeIni.bool(v.ombre, false);
    const accent = v.accent, txt = v.texte, dim = v.texte_secondaire, surface = v.surface;
    ctx.clearRect(0, 0, W, H);
    ctx.drawImage(bg, 0, 0);

    if (ThemeIni.bool(v.halos, true)) {
      for (const [x, y, rad, a] of [[40, 200, 110, 0.28], [290, 40, 80, 0.2]]) {
        const g = ctx.createRadialGradient(x, y, 0, x, y, rad);
        g.addColorStop(0, rgba(accent, a));
        g.addColorStop(1, rgba(accent, 0));
        ctx.fillStyle = g;
        ctx.fillRect(0, 0, W, H);
      }
    }

    const statusBar = () => {
      text(ctx, "LiteWorks", 8, 14, { size: 10, color: dim, font, shadow });
      text(ctx, "10:09", 160, 14, { size: 10, color: txt, font, align: "center", shadow });
      ctx.strokeStyle = dim;
      ctx.lineWidth = 1;
      roundRect(ctx, 290.5, 5.5, 20, 10, 2.5);
      ctx.stroke();
      ctx.fillStyle = accent;
      ctx.fillRect(293, 8, 12, 5);
      ctx.fillStyle = dim;
      ctx.fillRect(311, 8, 2, 5);
    };

    if (view === "liste") {
      text(ctx, "Paramètres", 16, 34, { size: 19, color: txt, font, shadow });
      panel(ctx, glass, 14, 46, 292, 200, r);
      const rows = [
        ["Apparence", "group"], ["Thèmes", "sel"], ["Extensions", "group"],
        ["Horloge", "on"], ["Snake", "on"], ["Chronomètre", "off"], ["Minuteur", "on"],
      ];
      let y = 66;
      for (const [label, kind] of rows) {
        if (kind === "group") {
          text(ctx, label, 26, y, { size: 10, color: accent, font, shadow });
          ctx.strokeStyle = rgba(accent, 0.35);
          ctx.beginPath();
          ctx.moveTo(30 + ctx.measureText(label).width + 4, y - 3.5);
          ctx.lineTo(296, y - 3.5);
          ctx.stroke();
          y += 20;
          continue;
        }
        if (kind === "sel") {
          roundRect(ctx, 22.5, y - 13.5, 275, 19, Math.min(r, 9));
          ctx.fillStyle = rgba(accent, 0.18);
          ctx.fill();
          ctx.strokeStyle = rgba(accent, 0.9);
          ctx.stroke();
          text(ctx, "›", 288, y, { size: 12, color: txt, font, align: "right" });
        }
        text(ctx, label, 28, y, { size: 11, color: txt, font, shadow });
        if (kind === "on" || kind === "off") {
          const on = kind === "on";
          roundRect(ctx, 268, y - 11, 26, 14, 7);
          ctx.fillStyle = on ? accent : "rgba(255,255,255,0.25)";
          ctx.fill();
          ctx.fillStyle = "#fff";
          ctx.beginPath();
          ctx.arc(on ? 287 : 275, y - 4, 5, 0, Math.PI * 2);
          ctx.fill();
        }
        y += 24;
      }
      return;
    }

    if (view === "horloge") {
      panel(ctx, glass, 40, 60, 240, 110, r);
      text(ctx, "10:09", 150, 132, { size: 58, color: accent, font, align: "center", shadow, weight: 300 });
      text(ctx, "36", 247, 132, { size: 22, color: accent, font, align: "center", shadow });
      text(ctx, "mercredi 4 novembre", 160, 156, { size: 12, color: dim, font, align: "center", shadow });
      return;
    }

    // Accueil : carrousel.
    statusBar();
    // Tuile suivante (à droite).
    ctx.save();
    roundRect(ctx, 236, 74, 74, 74, Math.max(10, r + 4));
    ctx.fillStyle = surface;
    ctx.fill();
    ctx.restore();
    snakeIcon(ctx, 273, 111, 26, accent);
    // Tuile précédente (à gauche, coupée).
    roundRect(ctx, -44, 74, 74, 74, Math.max(10, r + 4));
    ctx.fillStyle = surface;
    ctx.fill();
    // Tuile courante.
    const tx = 104, ty = 40, ts = 112, tr = Math.max(12, r + 8);
    ctx.save();
    ctx.shadowColor = rgba(accent, 0.55);
    ctx.shadowBlur = 18;
    roundRect(ctx, tx, ty, ts, ts, tr);
    const tg = ctx.createLinearGradient(0, ty, 0, ty + ts);
    tg.addColorStop(0, accent);
    tg.addColorStop(1, rgba(accent, 0.82));
    ctx.fillStyle = tg;
    ctx.fill();
    ctx.restore();
    ctx.lineWidth = 3;
    ctx.strokeStyle = "rgba(255,255,255,0.95)";
    roundRect(ctx, tx - 3.5, ty - 3.5, ts + 7, ts + 7, tr + 3);
    ctx.stroke();
    clockIcon(ctx, tx + ts / 2, ty + ts / 2, 28, "#fff");
    // Étiquette en verre.
    panel(ctx, glass, 82, 168, 156, 46, r);
    text(ctx, "Horloge", 160, 188, { size: 16, color: txt, font, align: "center", shadow });
    text(ctx, "L'heure, à votre façon", 160, 206, { size: 9.5, color: dim, font, align: "center", shadow });
    // Points de pagination.
    for (let i = 0; i < 6; i++) {
      ctx.fillStyle = i === 0 ? accent : "rgba(255,255,255,0.35)";
      if (i === 0) {
        roundRect(ctx, 121, 225, 16, 5, 2.5);
        ctx.fill();
      } else {
        ctx.beginPath();
        ctx.arc(140 + i * 10, 227.5, 2.5, 0, Math.PI * 2);
        ctx.fill();
      }
    }
  }

  // Petite vignette (canvas) d'un thème.
  function thumbnail(theme, view) {
    const c = document.createElement("canvas");
    c.width = W;
    c.height = H;
    render(c, theme, view);
    return c;
  }

  return { render, thumbnail, backgroundCanvas, W, H };
})();
