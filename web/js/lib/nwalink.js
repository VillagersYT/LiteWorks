// Édition de liens d'une app externe NumWorks (.nwa) en image binaire prête à
// écrire dans la zone des apps externes de la calculatrice.
//
// Réimplémentation indépendante (aucun code de nwlink n'est repris) des étapes
// que nwlink 1.0.0 confie à GNU ld 2.38 :
//   ld --script linker.ld --gc-sections --allow-multiple-definition
//      eadk.o app.nwa [extra-data.o]
//   objcopy --output-target binary
// avec le script d'édition de liens de nwlink (adresses du firmware lu par
// DFU). Sont reproduits : le ramasse-miettes de sections, la fusion des
// chaînes (SHF_MERGE | SHF_STRINGS, y compris des suffixes), le placement des
// sections orphelines .ARM.exidx et leur élagage (entrées CANTUNWIND
// redondantes), et les relocalisations ARM utilisées par GCC pour Cortex-M.
// Le résultat est comparé octet par octet à celui de nwlink par
// scripts/web-test.js.
//
// eadk.o (amorce _start + appels au noyau via la table du firmware) appartient
// à NumWorks : il n'est pas fourni ici, scripts/build-web.js le copie depuis
// l'installation locale de nwlink de l'utilisateur.
//
// Module UMD : require() sous Node, window.NwaLink dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.NwaLink = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const SHT_PROGBITS = 1, SHT_SYMTAB = 2, SHT_NOBITS = 8, SHT_REL = 9, SHT_RELA = 4, SHT_GROUP = 17;
  const SHT_ARM_EXIDX = 0x70000001;
  const SHF_WRITE = 1, SHF_ALLOC = 2, SHF_EXEC = 4, SHF_MERGE = 0x10, SHF_STRINGS = 0x20;
  const SHN_UNDEF = 0, SHN_ABS = 0xfff1, SHN_COMMON = 0xfff2, SHN_XINDEX = 0xffff;
  const STB_LOCAL = 0, STB_GLOBAL = 1, STB_WEAK = 2;
  const STT_SECTION = 3;

  const R_ARM_NONE = 0, R_ARM_ABS32 = 2, R_ARM_REL32 = 3, R_ARM_THM_CALL = 10, R_ARM_THM_JUMP24 = 30;
  const R_ARM_TARGET1 = 38, R_ARM_V4BX = 40, R_ARM_PREL31 = 42;
  const R_ARM_THM_MOVW_ABS_NC = 47 + 4, R_ARM_THM_MOVT_ABS = 48 + 4;

  class LinkError extends Error {}

  const align = (v, a) => (a > 1 ? Math.ceil(v / a) * a : v);
  const u32 = (v) => v >>> 0;

  // ------------------------------------------------------------------ ELF

  function cstr(bytes, offset) {
    let end = offset;
    while (end < bytes.length && bytes[end]) end++;
    let s = "";
    for (let i = offset; i < end; i++) s += String.fromCharCode(bytes[i]);
    return s;
  }

  function parseElf(bytes, fileName) {
    if (!(bytes instanceof Uint8Array)) bytes = new Uint8Array(bytes);
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (bytes[0] !== 0x7f || bytes[1] !== 0x45 || bytes[2] !== 0x4c || bytes[3] !== 0x46)
      throw new LinkError(`${fileName} : ce n'est pas un fichier ELF`);
    if (bytes[4] !== 1 || bytes[5] !== 1) throw new LinkError(`${fileName} : ELF 32 bits petit-boutiste attendu`);
    if (dv.getUint16(16, true) !== 1) throw new LinkError(`${fileName} : fichier objet relogeable attendu`);
    if (dv.getUint16(18, true) !== 40) throw new LinkError(`${fileName} : architecture ARM attendue`);
    const shoff = dv.getUint32(32, true), shentsize = dv.getUint16(46, true);
    let shnum = dv.getUint16(48, true), shstrndx = dv.getUint16(50, true);
    const sh = (i) => {
      const o = shoff + i * shentsize;
      return {
        nameOff: dv.getUint32(o, true), type: dv.getUint32(o + 4, true), flags: dv.getUint32(o + 8, true),
        offset: dv.getUint32(o + 16, true), size: dv.getUint32(o + 20, true), link: dv.getUint32(o + 24, true),
        info: dv.getUint32(o + 28, true), addralign: dv.getUint32(o + 32, true), entsize: dv.getUint32(o + 36, true),
      };
    };
    if (shnum === 0) shnum = sh(0).size;
    if (shstrndx === 0xffff) shstrndx = sh(0).link;
    const headers = [];
    for (let i = 0; i < shnum; i++) headers.push(sh(i));
    const strtab = headers[shstrndx];
    const file = { name: fileName, sections: [], symbols: [] };
    headers.forEach((h, i) => {
      file.sections.push({
        file, index: i, name: cstr(bytes, strtab.offset + h.nameOff), type: h.type, flags: h.flags,
        size: h.size, align: Math.max(1, h.addralign), entsize: h.entsize, link: h.link, info: h.info,
        data: h.type === SHT_NOBITS ? null : bytes.subarray(h.offset, h.offset + h.size),
        rels: [], kept: false, discarded: false,
      });
    });
    // Table des symboles (+ indices étendus éventuels).
    const symtabHeader = headers.findIndex((h) => h.type === SHT_SYMTAB);
    let xindex = null;
    headers.forEach((h) => {
      if (h.type === 18 /* SHT_SYMTAB_SHNDX */) xindex = new DataView(bytes.buffer, bytes.byteOffset + h.offset, h.size);
    });
    if (symtabHeader >= 0) {
      const h = headers[symtabHeader], names = headers[h.link];
      for (let i = 0, n = h.size / 16; i < n; i++) {
        const o = h.offset + i * 16;
        let shndx = dv.getUint16(o + 14, true);
        if (shndx === SHN_XINDEX && xindex) shndx = xindex.getUint32(i * 4, true);
        const info = bytes[o + 12];
        file.symbols.push({
          file, index: i, name: cstr(bytes, names.offset + dv.getUint32(o, true)), value: dv.getUint32(o + 4, true),
          size: dv.getUint32(o + 8, true), bind: info >> 4, type: info & 15, shndx,
        });
      }
    }
    // Relocalisations.
    headers.forEach((h) => {
      if (h.type === SHT_RELA) throw new LinkError(`${fileName} : relocalisations RELA non prises en charge`);
      if (h.type !== SHT_REL) return;
      const target = file.sections[h.info];
      for (let i = 0, n = h.size / 8; i < n; i++) {
        const o = h.offset + i * 8, info = dv.getUint32(o + 4, true);
        target.rels.push({ offset: dv.getUint32(o, true), type: info & 0xff, sym: file.symbols[info >>> 8] });
      }
    });
    // Groupes COMDAT : le premier groupe d'une signature gagne.
    file.groups = [];
    headers.forEach((h, i) => {
      if (h.type !== SHT_GROUP) return;
      const sig = file.symbols[h.info];
      const members = [];
      for (let k = 4; k < h.size; k += 4) members.push(file.sections[dv.getUint32(h.offset + k, true)]);
      file.groups.push({ signature: sig ? sig.name : "", flags: dv.getUint32(h.offset, true), members, section: file.sections[i] });
    });
    return file;
  }

  // Objet équivalent à « objcopy -I binary » + renommage, pour les données externes.
  function externalDataObject(data) {
    const file = { name: "extra-data.o", sections: [], symbols: [], groups: [] };
    const sec = {
      file, index: 1, name: ".rodata.eadk_external_data", type: SHT_PROGBITS, flags: SHF_ALLOC,
      size: data.length, align: 1, entsize: 0, link: 0, info: 0, data, rels: [], kept: false, discarded: false,
    };
    file.sections.push({ file, index: 0, name: "", type: 0, flags: 0, size: 0, align: 1, rels: [], data: null }, sec);
    file.symbols.push(
      { file, index: 0, name: "", value: 0, size: 0, bind: STB_LOCAL, type: 0, shndx: 0 },
      { file, index: 1, name: "_eadk_external_data_start", value: 0, size: 0, bind: STB_GLOBAL, type: 0, shndx: 1 },
      { file, index: 2, name: "_eadk_external_data_size", value: data.length, size: 0, bind: STB_GLOBAL, type: 0, shndx: SHN_ABS });
    return file;
  }

  // ------------------------------------------------------------ script

  const SCRIPT_SYMBOLS = [
    "_userland_trampoline_address", "_eadk_app_end", "_data_section_start_flash", "_data_section_start_ram",
    "_data_section_end_ram", "_bss_section_start_ram", "_bss_section_end_ram", "_heap_start", "_heap_end",
  ];

  // Sections de sortie du script de nwlink, dans l'ordre, avec leurs motifs.
  const OUTPUTS = [
    { name: ".eadk_app_info", region: "FLASH", patterns: [[".rodata.eadk_api_level", false]] },
    { name: ".rodata.eadk_app_name", region: "FLASH", patterns: [[".rodata.eadk_app_name", false]] },
    { name: ".rodata.eadk_app_icon", region: "FLASH", patterns: [[".rodata.eadk_app_icon", false]] },
    { name: ".text", region: "FLASH", patterns: [[".text", false], [".text.", true]] },
    { name: ".rodata", region: "FLASH", patterns: [[".rodata", false], [".rodata.", true]] },
    { name: ".data", region: "RAM", lma: "FLASH", patterns: [[".data", false], [".data.", true]] },
    { name: ".bss", region: "RAM", patterns: [[".bss", false], [".bss.", true]] },
  ];
  const KEEP = new Set([".rodata.eadk_api_level", ".rodata.eadk_app_name", ".rodata.eadk_app_icon"]);

  function outputFor(name) {
    for (let o = 0; o < OUTPUTS.length; o++) {
      for (let p = 0; p < OUTPUTS[o].patterns.length; p++) {
        const [pat, prefix] = OUTPUTS[o].patterns[p];
        if (prefix ? name.startsWith(pat) : name === pat) return [o, p];
      }
    }
    return null;
  }

  // ------------------------------------------------------- fusion de chaînes

  // Reproduit bfd/merge.c (binutils 2.38) pour les sections de chaînes de
  // caractères d'octets (entsize 1) : dédoublonnage dans l'ordre d'apparition,
  // puis suppression des chaînes qui sont le suffixe d'une autre.
  function mergeStrings(sections) {
    const table = new Map(); // chaîne (latin1) -> entrée
    const order = [];
    for (const sec of sections) {
      sec.strings = [];
      const d = sec.data;
      let p = 0;
      while (p < d.length) {
        let e = p;
        while (e < d.length && d[e]) e++;
        if (e >= d.length) throw new LinkError(`${sec.file.name}(${sec.name}) : chaîne non terminée`);
        let key = "";
        for (let i = p; i <= e; i++) key += String.fromCharCode(d[i]);
        let entry = table.get(key);
        if (!entry) {
          entry = { key, len: e - p + 1, sec, alignment: 1, index: 0, suffix: null };
          table.set(key, entry);
          order.push(entry);
        }
        sec.strings.push({ start: p, len: e - p + 1, entry });
        p = e + 1;
      }
    }
    if (!order.length) return;
    // Tri par chaîne retournée (sans le zéro final), comme strrevcmp.
    const sorted = order.slice();
    const rev = (a, b) => {
      let i = a.len - 2, j = b.len - 2, l = Math.min(a.len, b.len) - 1;
      while (l) {
        const ca = a.key.charCodeAt(i), cb = b.key.charCodeAt(j);
        if (ca !== cb) return ca - cb;
        i--; j--; l--;
      }
      return a.len - b.len;
    };
    sorted.sort(rev);
    let e = sorted[sorted.length - 1];
    for (let k = sorted.length - 2; k >= 0; k--) {
      const cmp = sorted[k];
      if (e.len > cmp.len && e.key.endsWith(cmp.key)) {
        cmp.suffix = e;
        cmp.alignment = 0;
      } else {
        e = cmp;
      }
    }
    // Positions des chaînes gardées, chacune dans sa section d'origine.
    for (const sec of sections) {
      sec.mergedSize = 0;
      sec.hasStrings = false;
    }
    for (const entry of order) {
      if (!entry.alignment) continue;
      entry.index = entry.sec.mergedSize;
      entry.sec.mergedSize += entry.len;
      entry.sec.hasStrings = true;
    }
    for (const entry of order) {
      if (entry.alignment) continue;
      let s = entry.suffix;
      entry.sec = s.sec;
      entry.index = s.index + (s.len - entry.len);
    }
    for (const sec of sections) {
      const out = new Uint8Array(sec.mergedSize);
      for (const entry of order) {
        if (entry.alignment && entry.sec === sec) {
          for (let i = 0; i < entry.len; i++) out[entry.index + i] = entry.key.charCodeAt(i);
        }
      }
      sec.data = out;
      sec.size = sec.mergedSize;
      sec.merged = true;
      if (!sec.hasStrings) sec.discarded = true;
    }
  }

  // Adresse finale d'un octet d'une section (gère les sections fusionnées).
  function sectionAddress(sec, offset) {
    if (!sec.merged) return u32(sec.addr + offset);
    for (const s of sec.strings) {
      if (offset >= s.start && offset < s.start + s.len) return u32(s.entry.sec.addr + s.entry.index + (offset - s.start));
    }
    throw new LinkError(`${sec.file.name}(${sec.name}) : décalage ${offset} hors des chaînes fusionnées`);
  }

  // ------------------------------------------------------------- liaison

  function link(options) {
    const { flashStart, flashLength, ramStart, ramLength, trampolineStart } = options;
    const log = options.log || (() => {});
    const files = [parseElf(options.eadk, "eadk.o"), parseElf(options.nwa, "app.nwa")];
    if (options.externalData) files.push(externalDataObject(options.externalData));

    // Groupes COMDAT.
    const groupSeen = new Set();
    for (const f of files) {
      for (const g of f.groups) {
        if (groupSeen.has(g.signature)) g.members.forEach((s) => (s.discarded = true));
        else groupSeen.add(g.signature);
      }
    }

    // Résolution des symboles globaux : premier fort, sinon premier faible.
    const globals = new Map();
    for (const f of files) {
      for (const sym of f.symbols) {
        if (sym.bind === STB_LOCAL || sym.shndx === SHN_UNDEF || !sym.name) continue;
        if (sym.shndx === SHN_COMMON) throw new LinkError(`${f.name} : symbole COMMON « ${sym.name} » non pris en charge`);
        if (sym.shndx !== SHN_ABS && f.sections[sym.shndx].discarded) continue;
        const prev = globals.get(sym.name);
        if (!prev || (prev.bind === STB_WEAK && sym.bind !== STB_WEAK)) globals.set(sym.name, sym);
      }
    }
    const scriptSymbols = new Map();
    const definition = (sym) => {
      if (sym.bind === STB_LOCAL) return sym;
      if (SCRIPT_SYMBOLS.includes(sym.name)) return { script: sym.name };
      return globals.get(sym.name) || null;
    };
    const symbolSection = (def) =>
      def && !def.script && def.shndx !== SHN_ABS && def.shndx !== SHN_UNDEF && def.shndx < 0xff00
        ? def.file.sections[def.shndx]
        : null;

    // Ramasse-miettes.
    const stack = [];
    const mark = (sec) => {
      if (!sec || sec.kept || sec.discarded) return;
      sec.kept = true;
      stack.push(sec);
    };
    const start = globals.get("_start");
    if (!start) throw new LinkError("_start introuvable (eadk.o)");
    mark(symbolSection(start));
    for (const f of files) for (const s of f.sections) if (KEEP.has(s.name) && s.flags & SHF_ALLOC) mark(s);
    const exidxOf = new Map();
    for (const f of files) {
      for (const s of f.sections) if (s.type === SHT_ARM_EXIDX) exidxOf.set(f.sections[s.link], s);
    }
    while (stack.length) {
      const sec = stack.pop();
      for (const r of sec.rels) mark(symbolSection(definition(r.sym)));
      const ex = exidxOf.get(sec);
      if (ex) mark(ex);
    }

    // Répartition dans les sections de sortie (ordre : fichier, puis section).
    const outputs = OUTPUTS.map((o) => ({ ...o, inputs: o.patterns.map(() => []) }));
    const exidxInputs = [];
    for (const f of files) {
      for (const s of f.sections) {
        if (!(s.flags & SHF_ALLOC) || !s.kept) continue;
        if (s.type === SHT_ARM_EXIDX) {
          exidxInputs.push(s);
          continue;
        }
        const where = outputFor(s.name);
        if (!where) throw new LinkError(`${f.name} : section « ${s.name} » non prise en charge`);
        outputs[where[0]].inputs[where[1]].push(s);
      }
    }
    for (const o of outputs) o.sections = [].concat(...o.inputs);

    // Fusion des chaînes (sections de chaînes, sans relocalisation, même
    // alignement, même section de sortie).
    for (const o of outputs) {
      const groups = new Map();
      for (const s of o.sections) {
        if (!(s.flags & SHF_MERGE) || s.size === 0 || s.rels.length) continue;
        if (!(s.flags & SHF_STRINGS) || s.entsize !== 1)
          throw new LinkError(`${s.file.name}(${s.name}) : fusion de constantes non prise en charge`);
        const key = `${s.flags}/${s.align}`;
        if (!groups.has(key)) groups.set(key, []);
        groups.get(key).push(s);
      }
      for (const g of groups.values()) mergeStrings(g);
      o.sections = o.sections.filter((s) => !s.discarded);
    }

    // Placement.
    const regions = {
      FLASH: { origin: flashStart, length: flashLength, current: flashStart },
      RAM: { origin: ramStart, length: ramLength, current: ramStart },
    };
    const maxAlign = (list) => list.reduce((a, s) => Math.max(a, s.align), 1);
    const place = (list, dot) => {
      for (const s of list) {
        dot = align(dot, s.align);
        s.addr = dot;
        dot += s.size;
      }
      return dot;
    };
    const layout = {};
    const exidxOut = { name: ".ARM.exidx", sections: [], entries: [] };

    for (const o of outputs) {
      const region = regions[o.region];
      let addr = o.name === ".eadk_app_info" ? region.origin : align(region.current, maxAlign(o.sections));
      o.addr = addr;
      let dot = addr;
      if (o.name === ".eadk_app_info") {
        dot += 4;
        dot = place(o.sections, dot);
        dot += 24;
      } else if (o.name === ".data" || o.name === ".bss") {
        dot = align(dot, 4);
        if (o.name === ".data") {
          scriptSymbols.set("_data_section_start_ram", dot);
        } else {
          scriptSymbols.set("_bss_section_start_ram", dot);
        }
        dot = place(o.sections, dot);
        scriptSymbols.set(o.name === ".data" ? "_data_section_end_ram" : "_bss_section_end_ram", dot);
      } else {
        dot = place(o.sections, dot);
      }
      o.size = dot - addr;
      region.current = dot;
      if (o.lma) {
        const lmaRegion = regions[o.lma];
        o.lmaAddr = align(lmaRegion.current, maxAlign(o.sections));
        lmaRegion.current = o.lmaAddr + o.size;
        scriptSymbols.set("_data_section_start_flash", o.lmaAddr);
      } else {
        o.lmaAddr = o.addr;
      }
      layout[o.name] = o;
      if (o.name === ".rodata") {
        scriptSymbols.set("_eadk_app_end", dot);
        // Orpheline .ARM.exidx, placée après .rodata.
        buildExidx(exidxInputs, outputs, exidxOut);
        if (exidxOut.entries.length) {
          exidxOut.addr = align(regions.FLASH.current, 4);
          exidxOut.size = exidxOut.entries.length * 8;
          exidxOut.lmaAddr = exidxOut.addr;
          regions.FLASH.current = exidxOut.addr + exidxOut.size;
        }
      }
    }
    const bss = layout[".bss"];
    scriptSymbols.set("_heap_start", bss.addr + bss.size);
    scriptSymbols.set("_heap_end", ramStart + ramLength);
    scriptSymbols.set("_userland_trampoline_address", trampolineStart);

    // Vérifications du script et des régions.
    if (regions.FLASH.current > flashStart + flashLength)
      throw new LinkError(`L'app dépasse la mémoire flash disponible de ${regions.FLASH.current - flashStart - flashLength} octets`);
    if (bss.addr + bss.size > ramStart + ramLength) throw new LinkError("L'app dépasse la RAM disponible");
    if (layout[".eadk_app_info"].size !== 32)
      throw new LinkError("Missing api level. Please define a .rodata.eadk_api_level section.");
    if (!layout[".rodata.eadk_app_name"].size) throw new LinkError("Missing app name.");
    if (!layout[".rodata.eadk_app_icon"].size) throw new LinkError("Missing app icon.");

    // Valeur d'un symbole.
    const missing = new Set();
    const symbolValue = (sym, addend) => {
      const def = definition(sym);
      if (def && def.script) return u32(scriptSymbols.get(def.script) + addend);
      if (!def) {
        missing.add(sym.name);
        return 0;
      }
      if (def.shndx === SHN_ABS) return u32(def.value + addend);
      const sec = def.file.sections[def.shndx];
      if (sec.merged && sec.kept) return sectionAddress(sec, def.value + addend);
      if (!sec.kept || sec.discarded) throw new LinkError(`${def.file.name} : « ${def.name || sec.name} » dans une section supprimée`);
      if (sec.type === SHT_ARM_EXIDX) throw new LinkError("référence directe à .ARM.exidx non prise en charge");
      return u32(sec.addr + def.value + addend);
    };

    // Application des relocalisations dans une copie du contenu.
    const contents = new Map();
    const relocate = (sec, data, addrOf) => {
      const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
      for (const r of sec.rels) {
        const P = addrOf(r.offset);
        const o = r.offset;
        switch (r.type) {
          case R_ARM_NONE:
          case R_ARM_V4BX:
            break;
          case R_ARM_ABS32:
          case R_ARM_TARGET1:
            dv.setUint32(o, symbolValue(r.sym, dv.getUint32(o, true) | 0), true);
            break;
          case R_ARM_REL32:
            dv.setUint32(o, u32(symbolValue(r.sym, dv.getUint32(o, true) | 0) - P), true);
            break;
          case R_ARM_PREL31: {
            const w = dv.getUint32(o, true);
            const a = (w << 1) >> 1;
            dv.setUint32(o, u32((w & 0x80000000) | (u32(symbolValue(r.sym, a) - P) & 0x7fffffff)), true);
            break;
          }
          case R_ARM_THM_CALL:
          case R_ARM_THM_JUMP24: {
            const hi = dv.getUint16(o, true), lo = dv.getUint16(o + 2, true);
            const s = (hi >> 10) & 1, j1 = (lo >> 13) & 1, j2 = (lo >> 11) & 1;
            const i1 = (~(j1 ^ s)) & 1, i2 = (~(j2 ^ s)) & 1;
            let a = (s << 24) | (i1 << 23) | (i2 << 22) | ((hi & 0x3ff) << 12) | ((lo & 0x7ff) << 1);
            a = (a << 7) >> 7;
            const def = definition(r.sym);
            if (!def && r.sym.bind === STB_WEAK) throw new LinkError(`branchement vers « ${r.sym.name} » (faible, non défini)`);
            const v = (symbolValue(r.sym, a) - P) | 0;
            if (v < -(1 << 24) || v >= 1 << 24) throw new LinkError(`branchement hors de portée vers « ${r.sym.name} »`);
            const S = (v >> 24) & 1, I1 = (v >> 23) & 1, I2 = (v >> 22) & 1;
            const J1 = (~(I1 ^ S)) & 1, J2 = (~(I2 ^ S)) & 1;
            dv.setUint16(o, (hi & 0xf800) | (S << 10) | ((v >> 12) & 0x3ff), true);
            dv.setUint16(o + 2, (lo & 0xd000) | (J1 << 13) | (J2 << 11) | ((v >> 1) & 0x7ff), true);
            break;
          }
          case R_ARM_THM_MOVW_ABS_NC:
          case R_ARM_THM_MOVT_ABS: {
            const hi = dv.getUint16(o, true), lo = dv.getUint16(o + 2, true);
            let a = ((hi & 0xf) << 12) | (((hi >> 10) & 1) << 11) | (((lo >> 12) & 7) << 8) | (lo & 0xff);
            a = (a << 16) >> 16;
            let v = symbolValue(r.sym, a);
            if (r.type === R_ARM_THM_MOVT_ABS) v >>>= 16;
            v &= 0xffff;
            dv.setUint16(o, (hi & 0xfbf0) | ((v >> 12) & 0xf) | (((v >> 11) & 1) << 10), true);
            dv.setUint16(o + 2, (lo & 0x8f00) | (((v >> 8) & 7) << 12) | (v & 0xff), true);
            break;
          }
          default:
            throw new LinkError(`${sec.file.name}(${sec.name}) : relocalisation ARM n°${r.type} non prise en charge`);
        }
      }
    };
    for (const o of outputs) {
      for (const s of o.sections) {
        if (s.type === SHT_NOBITS) continue;
        const data = new Uint8Array(s.data);
        if (!s.merged) relocate(s, data, (off) => u32(s.addr + off));
        contents.set(s, data);
      }
    }
    // .ARM.exidx : entrées gardées + CANTUNWIND ajoutées.
    const exidxData = new Uint8Array(exidxOut.entries.length * 8);
    {
      const dv = new DataView(exidxData.buffer);
      exidxOut.entries.forEach((e, k) => {
        const P = exidxOut.addr + k * 8;
        if (e.cantunwindAt !== undefined) {
          dv.setUint32(k * 8, u32(e.cantunwindAt - P) & 0x7fffffff, true);
          dv.setUint32(k * 8 + 4, 1, true);
          return;
        }
        const tmp = new Uint8Array(e.sec.data.subarray(e.offset, e.offset + 8));
        const fake = { file: e.sec.file, name: e.sec.name, rels: e.sec.rels.filter((r) => r.offset >= e.offset && r.offset < e.offset + 8).map((r) => ({ ...r, offset: r.offset - e.offset })) };
        relocate(fake, tmp, (off) => u32(P + off));
        exidxData.set(tmp, k * 8);
      });
    }
    if (missing.size) {
      const list = [...missing];
      throw new LinkError(
        `Symbole(s) indéfini(s) : ${list.join(", ")}` +
          (list.some((n) => n.startsWith("_eadk_external_data")) ? " (données externes manquantes)" : ""));
    }

    // .eadk_app_info.
    const info = layout[".eadk_app_info"];
    const infoData = new Uint8Array(32);
    {
      const dv = new DataView(infoData.buffer);
      dv.setUint32(0, 0xdec0beba, true);
      for (const s of info.sections) infoData.set(contents.get(s), s.addr - info.addr);
      const name = layout[".rodata.eadk_app_name"], icon = layout[".rodata.eadk_app_icon"];
      dv.setUint32(8, u32(name.addr - flashStart), true);
      dv.setUint32(12, icon.size, true);
      dv.setUint32(16, u32(icon.addr - flashStart), true);
      // Dans une expression du script, ld ignore le bit Thumb du symbole.
      dv.setUint32(20, u32((symbolValue(start, 0) & ~1) - flashStart), true);
      dv.setUint32(24, u32(scriptSymbols.get("_eadk_app_end") - flashStart), true);
      dv.setUint32(28, 0xdec0beba, true);
    }

    // Image binaire (objcopy -O binary) : de l'origine de la flash à la fin
    // de la dernière section chargée (adresses de chargement).
    const pieces = [{ lma: info.addr, data: infoData }];
    for (const o of outputs.slice(1)) {
      if (o.name === ".bss") continue;
      for (const s of o.sections) {
        if (s.type === SHT_NOBITS || !s.size) continue;
        pieces.push({ lma: o.lmaAddr + (s.addr - o.addr), data: contents.get(s) });
      }
    }
    if (exidxData.length) pieces.push({ lma: exidxOut.addr, data: exidxData });
    let end = 0;
    for (const p of pieces) end = Math.max(end, p.lma + p.data.length);
    const image = new Uint8Array(end - flashStart);
    for (const p of pieces) image.set(p.data, p.lma - flashStart);
    log(`Liaison : ${image.length} octets, .text ${layout[".text"].size}, .rodata ${layout[".rodata"].size}, ` +
      `.data ${layout[".data"].size}, .bss ${bss.size}`);
    return {
      image,
      entry: symbolValue(start, 0),
      symbols: Object.fromEntries(scriptSymbols),
      layout: Object.fromEntries(Object.entries(layout).map(([k, o]) => [k, { addr: o.addr, size: o.size, lma: o.lmaAddr }])),
    };
  }

  // Élagage des tables .ARM.exidx comme elf32_arm_fix_exidx_coverage.
  function buildExidx(inputs, outputs, out) {
    out.entries = [];
    const byText = new Map();
    for (const ex of inputs) byText.set(ex.file.sections[ex.link], ex);
    const code = [];
    for (const o of outputs) {
      for (const s of o.sections) if (s.flags & SHF_EXEC) code.push(s);
    }
    code.sort((a, b) => a.addr - b.addr);
    let lastType = -1, lastSecond = 0, lastText = null, lastExidx = null;
    const cantunwindAfter = (text) => out.entries.push({ cantunwindAt: text.addr + text.size });
    for (const sec of code) {
      const ex = byText.get(sec);
      if (!ex || !ex.kept || !ex.size) {
        if (lastType === 0 || !lastExidx) continue;
        if (sec.size === 0) continue;
        cantunwindAfter(lastText);
        lastType = 0;
        continue;
      }
      const dv = new DataView(ex.data.buffer, ex.data.byteOffset, ex.data.byteLength);
      for (let j = 0; j < ex.size; j += 8) {
        const second = dv.getUint32(j + 4, true);
        let elide = false, type;
        if (second === 1) {
          if (lastType === 0) elide = true;
          type = 0;
        } else if (second & 0x80000000) {
          if (lastSecond === second && lastType === 1) elide = true;
          type = 1;
          lastSecond = second;
        } else {
          type = 2;
        }
        if (!elide) out.entries.push({ sec: ex, offset: j });
        lastType = type;
      }
      lastExidx = ex;
      lastText = sec;
    }
    if (lastExidx && lastType !== 0) cantunwindAfter(lastText);
  }

  // Nom de l'app (section .rodata.eadk_app_name) sans tout lier.
  function appName(nwa) {
    const f = parseElf(nwa, "app.nwa");
    const s = f.sections.find((x) => x.name === ".rodata.eadk_app_name");
    return s ? cstr(s.data, 0) : null;
  }

  return { link, appName, parseElf, LinkError };
});
