// Sprint timer gate enclosure, version 2 (21 Dec 2026): shared sizes.
// One box design for both gates. Every size is in millimetres.
// Coordinates: x along the box from the sensor end, y from the front (LED) wall,
// z up from the top of the floor. "Inside" means inside the walls.
// Change a value here, then run render.sh to re-export the print files.
//
// box = 1: the first printed box (28 Dec 2026).
// box = 2: for the gate with the 2mm longer LED panel. Its slot and window are 2mm longer, the box
//          is 2mm wider behind the power bank to make room for the push button, and the power bank
//          lies logo side down so its button faces the back wall.
//          The base and lid differ from box 1. The tray, pole mount and reflector holder are the same.
box = 1;

$fn = 64;
eps = 0.01;
ov  = 0.5;              // how far features sink into walls and floor, so they print as one piece

// ---------- Printing (Bambu A1, 0.4mm nozzle, PETG) ----------
clear = 0.4;            // general clearance added to pockets

// ---------- Box ----------
wall    = 2.4;
floor_t = 2.4;
in_l    = 174;          // inside length
back_gap = box == 2 ? 2 : 0;   // extra room between the power bank and the back wall
in_w    = 100 + back_gap;   // inside width
in_h    = 64;           // inside height (floor top to wall top)
corner_r = 3;

// ---------- Lid ----------
lid_top  = 2.4;
lid_wall = 2.0;
lid_gap  = 0.35;        // gap between skirt and box wall
skirt    = 14;          // skirt hangs this far down the outside of the box
thumb_screw = 3.4;      // M3 thumb screw clearance hole
screw_boss = 9;         // square corner boss that holds the captive M3 nut
nut_z    = in_h - 8;    // captive nut height
m3_nut_af = 5.7;
m3_nut_t  = 2.6;
m3_hole   = 3.4;
m3_tap    = 2.6;        // hole for an M3 screw to cut its own thread

// ---------- Power bank (listing: 100 x 65 x 15, ports on a 65mm end) ----------
bank   = [100, 65, 15];
bank_o = [6, 34];       // sensor-end / front corner of the bank on the floor

// ---------- ESP32-S3 on the screw-terminal adapter ----------
board_pcb   = [81, 72];         // adapter PCB
board_holes = [73, 32];         // mounting holes, centre to centre (measured 21 Dec)
board_c     = [65, 51];         // board centre, inside coordinates. Leaves room for the jumper plugs that
                                // stand out of the terminals: 15mm at the front, 13mm (box 2: 15mm) at the back
standoff_h  = 5;                // printed spacers under the board

// ---------- Board tray ----------
tray   = [98, 80, 2.4];
tray_o = [16, 18, 28];          // tray corner: x, y, underside height
tray_feet = [[18, 36], [100, 48], [18, 90], [100, 90]];   // 6x6 feet that stand on the bank; [100,48] keeps clear of the board screw at that corner

// ---------- E3F-R2N1 sensor: M18 x 76 long, nut 23.5 across corners ----------
sensor_y   = 25;                // axis, from the front wall
sensor_z   = 14;                // axis, above the floor top
sensor_hole = 18 + 0.6;

// ---------- MAX7219 4-in-1 LED panel: 130 x 32 x 15 ----------
panel   = [box == 2 ? 132 : 130, 32, 14];
panel_x = 8.5;                  // sensor-end edge of the panel (slot clears the sensor's inner nut)
panel_z = 4;                    // bottom edge of the panel
pin_gap = [13, 27];             // z range of the opening for the 5 pins (pin end = USB end)
window_margin = 0.5;

// ---------- Buzzer module (MH-FMD, 32.3 x 13.1, one bolt hole) ----------
buzzer_x  = [112, 144.3];       // PCB along the back wall, pins at the USB-end (high-x) end
buzzer_z  = 42;                 // PCB centre height
buzzer_hole_x = 131;            // bolt hole (check against yours)
buzzer_c  = 121;                // buzzer centre along x
buzzer_standoff = 9.5;          // wall to PCB

// ---------- On/off switch (303 inline, estimate 60 x 20 x 15) ----------
switch_box = [142.5, 31, 174, 96.5];   // pocket x0, y0, x1, y1: 29.5 x 65.5 for the 29 x 64 switch (measured 23 Dec)
pocket_h   = 5;

// ---------- Pole mount (34mm pole) ----------
pole_d       = 34;
pole_fit     = 0.5;
socket_depth = 40;
socket_wall  = 3;
mount_t      = 4;
mount_c      = [123, 56];       // under the cable bay, clear of the bank
mount_pitch  = [26, 36];

// ---------- Reflector: 50 x 50 x 8, 12mm tab on top with two slots ----------
refl       = [50, 50, 8];
refl_tab   = 12;
refl_slots = 28;                // slot centres apart (estimate from photo)

// ---------- Push button for the power bank's own button (box 2 only) ----------
// The bank's button is on a long side near the ports. Measured by Craig, 28 Dec 2026.
bank_btn_from_ports = 15;       // button centre, from the ports end of the bank
bank_btn_from_plain = 5;        // button centre, from the plain face (the one without the logo)
btn_x = bank_o[0] + bank[0] - bank_btn_from_ports;
btn_z = bank[2] - bank_btn_from_plain;   // logo side down, so the plain face is on top
btn     = [14, 9];              // push button: length along the wall, height
btn_cut = 3;                    // 45 degree top corners, so the hole needs only an 8mm bridge
btn_fit = 0.35;                 // gap all round in the hole
btn_flange = [3, 1.2];          // stops it falling out: overhang at each end, thickness
btn_nub = 1.0;                  // ridge that presses the bank's button
btn_out = 3;                    // how far it stands out of the box
bank_pad = 2.4;                 // ribs on the back wall that keep the bank off the push button

// ---------- Derived ----------
out_l = in_l + 2*wall;
out_w = in_w + 2*wall;
out_h = in_h + floor_t;
// beam height above the top of the pole
beam_above_pole = floor_t + sensor_z;   // the pole runs through the flange right up to the box floor
