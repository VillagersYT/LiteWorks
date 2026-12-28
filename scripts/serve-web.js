// Petit serveur local pour le site LiteWorks (web/), sur http://localhost:8080.
// WebUSB exige un contexte sécurisé : « localhost » en est un. Le serveur
// n'écoute que sur cette machine (127.0.0.1) : rien n'est publié.
// Usage : node scripts/serve-web.js [port]
const http = require("http");
const fs = require("fs");
const path = require("path");

const ROOT = path.resolve(__dirname, "..", "web");
const PORT = parseInt(process.argv[2] || process.env.PORT || "8080", 10);
const HOST = process.env.LW_HOST || "127.0.0.1";
const TYPES = {
  ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8",
  ".json": "application/json; charset=utf-8", ".png": "image/png", ".jpg": "image/jpeg", ".svg": "image/svg+xml",
  ".ico": "image/x-icon", ".lsc": "text/plain; charset=utf-8", ".ini": "text/plain; charset=utf-8",
  ".webmanifest": "application/manifest+json", ".liteworks": "application/octet-stream",
};

http
  .createServer((req, res) => {
    let url = decodeURIComponent((req.url || "/").split("?")[0]);
    if (url.endsWith("/")) url += "index.html";
    const file = path.normalize(path.join(ROOT, url));
    if (!file.startsWith(ROOT)) {
      res.writeHead(403).end();
      return;
    }
    fs.stat(file, (err, st) => {
      if (err || !st.isFile()) {
        res.writeHead(404, { "Content-Type": "text/plain; charset=utf-8" }).end("Introuvable");
        return;
      }
      res.writeHead(200, {
        "Content-Type": TYPES[path.extname(file).toLowerCase()] || "application/octet-stream",
        "Content-Length": st.size,
        "Cache-Control": "no-cache",
      });
      fs.createReadStream(file).pipe(res);
    });
  })
  .listen(PORT, HOST, () => console.log(`Bibliothèque LiteWorks : http://localhost:${PORT}/  (Ctrl+C pour arrêter)`));
