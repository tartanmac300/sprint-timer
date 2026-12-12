// Try the phone app on a PC without any hardware.
//   cd tools/sim && npm install && npm start     then open http://localhost:8080
// Runs the real timing logic (lib/core) compiled for the PC, with "Test start" /
// "Test finish" standing in for the beams. Data is kept in tools/sim/sim-data/.
const http = require("http");
const fs = require("fs");
const path = require("path");
const { spawn, execFileSync } = require("child_process");
const { WebSocketServer } = require("ws");

const root = path.resolve(__dirname, "../..");
const bin = path.join(root, ".pio", "native", "sim_brain");
const deps = path.join(root, ".pio", "native-deps", "ArduinoJson");
const port = +(process.env.PORT || 8080);

if (!fs.existsSync(path.join(deps, "src"))) {
  execFileSync("git", ["clone", "-q", "--depth", "1", "--branch", "v7.4.2",
    "https://github.com/bblanchon/ArduinoJson", deps], { stdio: "inherit" });
}
fs.mkdirSync(path.dirname(bin), { recursive: true });
execFileSync("g++", ["-std=c++17", "-O1", "-I", path.join(root, "lib/core"), "-isystem", path.join(deps, "src"),
  path.join(__dirname, "sim_brain.cpp"), path.join(root, "lib/core/Brain.cpp"), "-o", bin], { stdio: "inherit" });

const brain = spawn(bin, [process.env.SIM_DATA || path.join(__dirname, "sim-data")], { stdio: ["pipe", "pipe", "inherit"] });
brain.on("exit", (c) => { console.error("brain exited", c); process.exit(1); });

const clients = new Map();
let nextId = 1;
const csvWaiters = new Map();
let buf = "";
brain.stdout.on("data", (chunk) => {
  buf += chunk;
  let nl;
  while ((nl = buf.indexOf("\n")) >= 0) {
    const line = buf.slice(0, nl);
    buf = buf.slice(nl + 1);
    let m;
    try { m = JSON.parse(line); } catch (_) { continue; }
    if (csvWaiters.has(m.client)) { csvWaiters.get(m.client)(m.msg); csvWaiters.delete(m.client); continue; }
    if (m.client === 0) for (const ws of clients.values()) ws.send(m.msg);
    else if (clients.has(m.client)) clients.get(m.client).send(m.msg);
  }
});

const server = http.createServer((req, res) => {
  if (req.url === "/runs.csv") {
    const id = 100000 + nextId++;
    csvWaiters.set(id, (csv) => { res.writeHead(200, { "Content-Type": "text/csv" }); res.end(csv); });
    brain.stdin.write(JSON.stringify({ csv: id }) + "\n");
    return;
  }
  res.writeHead(200, { "Content-Type": "text/html", "Cache-Control": "no-cache" });
  res.end(fs.readFileSync(path.join(root, "web/index.html")));
});
const wss = new WebSocketServer({ server, path: "/ws" });
wss.on("connection", (ws) => {
  const id = nextId++;
  clients.set(id, ws);
  ws.on("message", (data) => brain.stdin.write(JSON.stringify({ client: id, msg: data.toString() }) + "\n"));
  ws.on("close", () => clients.delete(id));
});
server.listen(port, () => console.log(`Sprint timer simulator: http://localhost:${port}`));
