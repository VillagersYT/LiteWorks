// Installation d'apps externes sur une calculatrice NumWorks par WebUSB.
//
// EXPÉRIMENTAL — jamais essayé sur une vraie calculatrice. Réimplémentation
// indépendante (aucun code de nwlink n'est repris) du protocole qu'utilise
// « nwlink install-nwa » (nwlink 1.0.0, NumWorks), observé dans son paquet :
//
//  1. Connexion USB (vendeur 0x0483, produit 0xA291), interface DFU
//     (classe 0xFE, sous-classe 1), transferts de 2048 octets.
//  2. Plan mémoire lu dans le nom de l'interface DFU (format DfuSe
//     « @Nom/0xADRESSE/NN*TTTKg,... »).
//  3. En-têtes du firmware : « slot info » en RAM (alternative 1, magique
//     0xBADBEEEF), en-tête noyau (0xF00DC0DE : version), en-tête userland
//     (0xFEEDC0DE : zone des apps externes en flash et en RAM). La table
//     d'appels du noyau (« trampoline ») suit l'en-tête userland.
//  4. Liaison de l'app à l'adresse de la zone des apps externes
//     (NwaLink.link), complétée à 64 Ko avec 0xFF, + 64 Ko de 0xFF de fin.
//  5. Effacement des pages, écriture (DfuSe : 0x41 effacer, 0x21 adresse,
//     DNLOAD bloc 2), puis sortie du mode DFU.
//
// ATTENTION : l'écriture REMPLACE toutes les apps externes déjà installées.
(function (root) {
  "use strict";

  const VENDOR = 0x0483, PRODUCT_EPSILON = 0xa291;
  const TRANSFER = 2048;
  const APP_SECTOR = 0x10000;
  // Requêtes DFU.
  const DNLOAD = 1, UPLOAD = 2, GETSTATUS = 3, CLRSTATUS = 4, GETSTATE = 5, ABORT = 6;
  // États DFU.
  const S_IDLE = 2, S_DNBUSY = 4, S_DNLOAD_IDLE = 5, S_MANIFEST = 7, S_ERROR = 10;
  const MODELS = {
    N0110: { ram: [0x20000000, 0x20040000], flash: [[0x08000000, 0x08010000], [0x90000000, 0x90800000]] },
    N0115: { ram: [0x20000000, 0x20040000], flash: [[0x08000000, 0x08010000], [0x90000000, 0x90800000]] },
    N0120: { ram: [0x24000000, 0x24050000], flash: [[0x08000000, 0x08080000], [0x90000000, 0x90800000]] },
  };
  const MAGIC = {
    firmware: [0xf0, 0x0d, 0xc0, 0xde],
    userland: [0xfe, 0xed, 0xc0, 0xde],
    slot: [0xba, 0xdb, 0xee, 0xef],
  };

  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  const hex = (v) => "0x" + (v >>> 0).toString(16).padStart(8, "0");
  const startsWith = (a, m, at = 0) => m.every((b, i) => a[at + i] === b);
  const endsWith = (a, m) => a.length >= m.length && startsWith(a, m, a.length - m.length);
  const cstring = (a, at) => {
    let e = at;
    while (e < a.length && a[e]) e++;
    return new TextDecoder().decode(a.subarray(at, e));
  };

  class Dfu {
    constructor(device, log) {
      this.device = device;
      this.log = log;
      this.iface = 0;
    }

    async open() {
      const d = this.device;
      if (!d.opened) await d.open();
      if (!d.configuration || d.configuration.configurationValue !== 1) await d.selectConfiguration(1);
      let found = null;
      for (const itf of d.configuration.interfaces) {
        for (const alt of itf.alternates) {
          if (alt.interfaceClass === 0xfe && alt.interfaceSubclass === 1 && (alt.interfaceProtocol === 1 || alt.interfaceProtocol === 2)) {
            found = found || { itf, alt };
          }
        }
      }
      if (!found) throw new Error("Interface DFU introuvable : la calculatrice est-elle bien sur l'écran de connexion USB ?");
      this.iface = found.itf.interfaceNumber;
      if (!found.itf.claimed) await d.claimInterface(this.iface);
      await d.selectAlternateInterface(this.iface, 0);
      this.interfaceName = found.itf.alternates[0].interfaceName;
    }

    async close() {
      try {
        if (this.device.opened) await this.device.close();
      } catch (e) {
        /* déjà déconnectée */
      }
    }

    async out(request, data = new ArrayBuffer(0), value = 0) {
      const r = await this.device.controlTransferOut(
        { requestType: "class", recipient: "interface", request, value, index: this.iface }, data);
      if (r.status !== "ok") throw new Error(`requête DFU ${request} : ${r.status}`);
      return r.bytesWritten;
    }

    async in(request, length, value = 0) {
      const r = await this.device.controlTransferIn(
        { requestType: "class", recipient: "interface", request, value, index: this.iface }, length);
      if (r.status !== "ok") throw new Error(`requête DFU ${request} : ${r.status}`);
      return r.data;
    }

    async getState() {
      return (await this.in(GETSTATE, 1)).getUint8(0);
    }

    async getStatus() {
      const d = await this.in(GETSTATUS, 6);
      return {
        status: d.getUint8(0),
        pollTimeout: d.getUint8(1) | (d.getUint8(2) << 8) | (d.getUint8(3) << 16),
        state: d.getUint8(4),
      };
    }

    async abortToIdle() {
      await this.out(ABORT);
      let state = await this.getState();
      if (state === S_ERROR) {
        await this.out(CLRSTATUS);
        state = await this.getState();
      }
      if (state !== S_IDLE) throw new Error(`état DFU ${state} au lieu de dfuIDLE`);
    }

    async pollUntil(predicate, waitMs = null) {
      let st = await this.getStatus();
      if (st.status !== 0) throw new Error(`statut DFU ${st.status}`);
      const wait = waitMs !== null ? waitMs : st.pollTimeout;
      while (!predicate(st.state) && st.state !== S_ERROR) {
        await sleep(wait);
        st = await this.getStatus();
        if (st.status !== 0) throw new Error(`statut DFU ${st.status}`);
      }
      return st;
    }

    async setAddress(address) {
      const cmd = new DataView(new ArrayBuffer(5));
      cmd.setUint8(0, 0x21);
      cmd.setUint32(1, address, true);
      for (let attempt = 0; attempt < 10; attempt++) {
        await this.out(DNLOAD, cmd.buffer, 0);
        const st = await this.pollUntil((s) => s !== S_DNBUSY, 0);
        if (st.state === S_DNLOAD_IDLE) return;
      }
      throw new Error(`impossible de régler l'adresse ${hex(address)}`);
    }

    async upload(address, length, alt = 0) {
      await this.device.selectAlternateInterface(this.iface, alt);
      try {
        if ((await this.getState()) !== S_IDLE) await this.abortToIdle();
        await this.setAddress(address);
        await this.abortToIdle();
        const out = new Uint8Array(length);
        let done = 0, block = 2;
        while (done < length) {
          const n = Math.min(TRANSFER, length - done);
          const data = await this.in(UPLOAD, n, block++);
          if (!data.byteLength) throw new Error("lecture vide");
          out.set(new Uint8Array(data.buffer, data.byteOffset, data.byteLength), done);
          done += data.byteLength;
        }
        await this.abortToIdle();
        return out;
      } catch (e) {
        try {
          await this.abortToIdle();
        } catch (e2) {
          /* rien */
        }
        throw new Error(`lecture de ${length} octets à ${hex(address)} : ${e.message}`);
      } finally {
        if (alt !== 0) await this.device.selectAlternateInterface(this.iface, 0);
      }
    }

    async erasePage(address) {
      if ((await this.getState()) !== S_IDLE) await this.abortToIdle();
      const cmd = new DataView(new ArrayBuffer(5));
      cmd.setUint8(0, 0x41);
      cmd.setUint32(1, address, true);
      for (let attempt = 0; ; attempt++) {
        await this.out(DNLOAD, cmd.buffer, 0);
        const st = await this.getStatus();
        if (st.status !== 0) throw new Error(`effacement ${hex(address)} : statut ${st.status}`);
        if (st.state === S_DNBUSY || st.state === S_DNLOAD_IDLE) break;
        if (attempt > 10) throw new Error(`effacement ${hex(address)} : état ${st.state}`);
      }
      const st = await this.pollUntil((s) => s !== S_DNBUSY);
      if (st.status !== 0) throw new Error(`effacement ${hex(address)} : statut ${st.status}`);
    }

    async download(address, data, progress) {
      let done = 0;
      while (done < data.length) {
        const n = Math.min(TRANSFER, data.length - done);
        await this.setAddress(address + done);
        await this.out(DNLOAD, data.slice(done, done + n), 2);
        await this.pollUntil((s) => s === S_DNLOAD_IDLE);
        done += n;
        if (progress) progress(done / data.length);
      }
    }

    async leave(address) {
      await this.setAddress(address);
      await this.out(DNLOAD, new ArrayBuffer(0), 2);
      try {
        await this.pollUntil((s) => s === S_MANIFEST);
      } catch (e) {
        /* la calculatrice redémarre et se déconnecte : normal */
      }
    }
  }

  // Plan mémoire DfuSe : « @Nom/0xADRESSE/NN*TTTKg,MM*UUUKg/0xADRESSE/... ».
  function parseMemoryLayout(name) {
    const parts = String(name || "").split("/");
    const segments = [];
    for (let i = 1; i + 1 < parts.length; i += 2) {
      let address = parseInt(parts[i], 16);
      for (const spec of parts[i + 1].split(",")) {
        const m = /(\d+)\*(\d+)([BKM ])(\w)/.exec(spec);
        if (!m) continue;
        const pages = parseInt(m[1], 10);
        let size = parseInt(m[2], 10);
        if (m[3] === "K") size *= 1024;
        else if (m[3] === "M") size *= 1048576;
        segments.push({ address, pages, pageSize: size, end: address + pages * size, type: m[4] });
        address += pages * size;
      }
    }
    return segments;
  }

  class Calculator {
    constructor(device, log) {
      this.device = device;
      this.log = log || (() => {});
      this.dfu = new Dfu(device, this.log);
    }

    static supported() {
      return typeof navigator !== "undefined" && !!navigator.usb;
    }

    static async request(log) {
      if (!Calculator.supported()) throw new Error("WebUSB indisponible : utilisez Chrome ou Edge (PC ou Android).");
      const device = await navigator.usb.requestDevice({ filters: [{ vendorId: VENDOR, productId: PRODUCT_EPSILON }] });
      return new Calculator(device, log);
    }

    model() {
      const d = this.device;
      const bcd = (d.deviceVersionMajor << 8) | (d.deviceVersionMinor << 4) | d.deviceVersionSubminor;
      if (bcd === 0x0120) return "N0120";
      if (bcd === 0x0115) return "N0115";
      if (bcd === 0x0110) return "N0110";
      if (bcd === 0x0200) return "N0200";
      return null;
    }

    async readInfos() {
      const log = this.log;
      await this.dfu.open();
      log(`Connectée : ${this.device.productName || "?"} (n° ${this.device.serialNumber || "?"})`);
      const model = this.model();
      if (!model || !MODELS[model]) {
        throw new Error(`Modèle non pris en charge (${model || "inconnu"}) : N0110, N0115 ou N0120 attendu.`);
      }
      const spec = MODELS[model];
      this.layout = parseMemoryLayout(this.dfu.interfaceName);
      log(`Modèle ${model}, plan mémoire : ${this.dfu.interfaceName || "(nom d'interface absent)"}`);
      if (!this.layout.length) throw new Error("Plan mémoire DFU illisible.");
      const flashBase = this.layout[0].address;

      // Anciens firmwares : en-tête à une position fixe de la flash interne.
      for (const [offset, size] of [[428, 24], [452, 32]]) {
        const h = await this.dfu.upload(flashBase + offset, size);
        if (startsWith(h, MAGIC.firmware) && endsWith(h, MAGIC.firmware)) {
          throw new Error(`Firmware Epsilon ${cstring(h, 4)} trop ancien pour les apps externes : mettez la calculatrice à jour.`);
        }
      }
      // Firmware récent : « slot info » en RAM (alternative 1).
      const slot = await this.dfu.upload(spec.ram[0], 16, 1);
      if (!startsWith(slot, MAGIC.slot) || !endsWith(slot, MAGIC.slot)) throw new Error("En-tête « slot info » illisible.");
      const sv = new DataView(slot.buffer);
      const kernelHeader = sv.getUint32(4, true), userlandHeader = sv.getUint32(8, true);
      const kh = await this.dfu.upload(kernelHeader, 24);
      const infos = { model };
      if (startsWith(kh, MAGIC.firmware)) {
        infos.version = cstring(kh, 4);
        infos.patch = cstring(kh, 12);
      }
      const uh = await this.dfu.upload(userlandHeader, 48);
      if (!startsWith(uh, MAGIC.userland)) throw new Error("En-tête userland illisible.");
      const uv = new DataView(uh.buffer);
      infos.userlandVersion = cstring(uh, 4);
      let n = 12;
      infos.storageAddress = uv.getUint32(n, true); n += 4;
      infos.storageSize = uv.getUint32(n, true); n += 4;
      infos.appsFlashStart = uv.getUint32(n, true); n += 4;
      infos.appsFlashEnd = uv.getUint32(n, true); n += 4;
      if (!startsWith(uh, MAGIC.userland, n)) {
        infos.appsRamStart = uv.getUint32(n, true); n += 4;
        infos.appsRamEnd = uv.getUint32(n, true); n += 4;
        if (!startsWith(uh, MAGIC.userland, n)) {
          n += 8; // nom de l'appareil
        }
      }
      if (!startsWith(uh, MAGIC.userland, n)) throw new Error("En-tête userland inattendu (format inconnu).");
      if (infos.appsRamStart === undefined) throw new Error("Ce firmware n'indique pas la RAM des apps externes.");
      infos.trampoline = userlandHeader + n + 4 + 8;
      this.infos = infos;
      log(`Epsilon ${infos.version || "?"} (${infos.patch || "?"}), apps externes : flash ${hex(infos.appsFlashStart)}-` +
        `${hex(infos.appsFlashEnd)}, RAM ${hex(infos.appsRamStart)}-${hex(infos.appsRamEnd)}, table ${hex(infos.trampoline)}`);
      return infos;
    }

    // apps : [{ nwa: Uint8Array, externalData: Uint8Array|null }], eadk : Uint8Array (eadk.o).
    buildImage(apps, eadk) {
      const i = this.infos;
      const end = i.appsFlashEnd;
      let at = i.appsFlashStart;
      const chunks = [];
      for (const app of apps) {
        if (at >= end) throw new Error("Plus de place dans la zone des apps externes.");
        const linked = root.NwaLink.link({
          nwa: app.nwa, eadk, externalData: app.externalData,
          flashStart: at, flashLength: end - at,
          ramStart: i.appsRamStart, ramLength: i.appsRamEnd - i.appsRamStart,
          trampolineStart: i.trampoline, log: this.log,
        });
        const size = Math.ceil(linked.image.length / APP_SECTOR) * APP_SECTOR;
        const padded = new Uint8Array(size).fill(0xff);
        padded.set(linked.image);
        chunks.push(padded);
        at += size;
      }
      if (at < end) {
        chunks.push(new Uint8Array(APP_SECTOR).fill(0xff));
        at += APP_SECTOR;
      }
      if (at > end) throw new Error("L'ensemble dépasse la zone des apps externes de la calculatrice.");
      const image = new Uint8Array(chunks.reduce((a, c) => a + c.length, 0));
      let o = 0;
      for (const c of chunks) {
        image.set(c, o);
        o += c.length;
      }
      return image;
    }

    async install(apps, eadk, progress) {
      const log = this.log;
      if (!this.infos) await this.readInfos();
      const image = this.buildImage(apps, eadk);
      const start = this.infos.appsFlashStart;
      log(`Image à écrire : ${(image.length / 1024).toFixed(0)} Ko à ${hex(start)}`);
      // Pages à effacer.
      const pages = [];
      for (const seg of this.layout) {
        for (let p = 0; p < seg.pages; p++) {
          const a = seg.address + p * seg.pageSize;
          if (a + seg.pageSize > start && a < start + image.length) pages.push(a);
        }
      }
      if (!pages.length || pages[0] !== start) throw new Error(`Adresse ${hex(start)} non alignée sur une page de la flash.`);
      log(`Effacement de ${pages.length} page(s)…`);
      for (let k = 0; k < pages.length; k++) {
        await this.dfu.erasePage(pages[k]);
        if (progress) progress(0.2 * ((k + 1) / pages.length), "Effacement");
      }
      log("Écriture…");
      await this.dfu.download(start, image, (f) => progress && progress(0.2 + 0.8 * f, "Écriture"));
      log("Écriture terminée, redémarrage de la calculatrice.");
      await this.dfu.leave(start);
      await this.dfu.close();
    }
  }

  root.NumworksUsb = { Calculator, parseMemoryLayout, VENDOR, PRODUCT_EPSILON };
})(typeof self !== "undefined" ? self : this);
