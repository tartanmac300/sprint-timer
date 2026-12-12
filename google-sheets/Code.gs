/**
 * Sprint Timer: Google Sheets receiver.
 *
 * The finish gate posts new runs here when it's on home Wi-Fi, and gets the
 * squad list back. Setup steps are in docs/google-sheets.md:
 *   1. New Google Sheet > Extensions > Apps Script, paste this file.
 *   2. Change SECRET_KEY below to something only you know.
 *   3. Run setup() once (creates the tabs).
 *   4. Deploy > New deployment > Web app, execute as Me, access Anyone.
 *   5. Put the /exec URL and the key into the app's Settings.
 */
const SECRET_KEY = 'change-me';

function setup() {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  const players = sheet_(ss, 'Players', ['Name', 'Active']);
  const runs = sheet_(ss, 'Runs', ['Run ID', 'Date', 'Session', 'Player', 'Distance (m)', 'Run', 'Time (s)']);
  runs.getRange('B:B').setNumberFormat('dd/mm/yyyy hh:mm');
  runs.getRange('G:G').setNumberFormat('0.00');
  const summary = sheet_(ss, 'Summary', []);
  summary.clear();
  summary.getRange('A1').setValue('Personal bests (fastest time per player and distance)');
  summary.getRange('A2').setFormula(
    "=IFERROR(QUERY(Runs!A:G, \"select D, E, min(G), avg(G), count(G) where D is not null " +
    "group by D, E order by E, min(G) label min(G) 'Best (s)', avg(G) 'Average (s)', count(G) 'Runs'\", 1), \"No runs yet\")");
  summary.getRange('C:D').setNumberFormat('0.00');
  if (players.getLastRow() < 2) players.getRange('A2:B2').setValues([['(add first names here)', false]]);
}

function doPost(e) {
  try {
    const body = JSON.parse(e.postData.contents);
    if (body.key !== SECRET_KEY) return json_({ ok: false, error: 'bad key' });
    const lock = LockService.getScriptLock();
    lock.waitLock(20000);
    try {
      const ss = SpreadsheetApp.getActiveSpreadsheet();
      const runs = ss.getSheetByName('Runs');
      const players = ss.getSheetByName('Players');
      if (!runs || !players) return json_({ ok: false, error: 'run setup() first' });

      // Skip runs already in the sheet (a retried upload).
      const have = new Set();
      if (runs.getLastRow() > 1) {
        runs.getRange(2, 1, runs.getLastRow() - 1, 1).getValues().forEach(function (r) { have.add(Number(r[0])); });
      }
      const rows = (body.runs || []).filter(function (r) { return !have.has(Number(r.id)); }).map(function (r) {
        return [r.id, r.epoch ? new Date(r.epoch * 1000) : '', r.session, r.player, r.distance, r.runNo, r.time];
      });
      if (rows.length) runs.getRange(runs.getLastRow() + 1, 1, rows.length, 7).setValues(rows);

      // Players: add any the unit knows that the sheet doesn't, then send the sheet's list back.
      const list = players.getLastRow() > 1 ? players.getRange(2, 1, players.getLastRow() - 1, 2).getValues() : [];
      const known = new Set(list.map(function (p) { return String(p[0]).trim().toLowerCase(); }));
      (body.players || []).forEach(function (p) {
        if (p.name && !known.has(p.name.toLowerCase())) {
          players.appendRow([p.name, p.active !== false]);
          list.push([p.name, p.active !== false]);
          known.add(p.name.toLowerCase());
        }
      });
      const out = list.filter(function (p) { return String(p[0]).trim() && String(p[0]).charAt(0) !== '('; })
        .map(function (p) { return { name: String(p[0]).trim(), active: p[1] !== false && p[1] !== 'FALSE' }; });
      return json_({ ok: true, added: rows.length, players: out });
    } finally {
      lock.releaseLock();
    }
  } catch (err) {
    return json_({ ok: false, error: String(err) });
  }
}

function doGet() {
  return json_({ ok: true, hello: 'Sprint Timer sheet is live' });
}

function sheet_(ss, name, header) {
  let sh = ss.getSheetByName(name);
  if (!sh) sh = ss.insertSheet(name);
  if (header.length && sh.getLastRow() === 0) {
    sh.appendRow(header);
    sh.setFrozenRows(1);
    sh.getRange(1, 1, 1, header.length).setFontWeight('bold');
  }
  return sh;
}

function json_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}
