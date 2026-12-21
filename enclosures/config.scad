// Sprint timer enclosures: shared dimensions.
// Every size is in millimetres. Change a value here, then re-run render.sh.
// Values marked (MEASURE) are best guesses until the real parts are measured.

// ---------- Printing (Bambu A1, 256mm bed, 0.4mm nozzle) ----------
clear      = 0.4;   // general fit clearance added to pockets and holes
$fn        = 64;

// ---------- Slalom pole (MEASURE) ----------
pole_d          = 25;   // outside diameter of the pole top: 25 or 34
pole_fit        = 0.5;  // extra on the socket bore so it slides on easily
socket_depth    = 40;   // how far the socket slides down the pole
socket_wall     = 3;

// ---------- Box ----------
wall       = 2.4;
floor_t    = 2.4;
in_l       = 165;   // inside length (along the beam, sensor end to USB end)
in_w       = 102;   // inside width (fits the board tray beside the LED matrix posts)
in_h       = 75;    // inside height (floor top to wall top); keep the window below the lid skirt

// ---------- Lid ----------
lid_top    = 2.4;
lid_wall   = 2.0;
lid_gap    = 0.35;  // gap between skirt and box wall
skirt      = 14;    // how far the lid skirt hangs down the outside of the box
plug       = 5;     // locating rim that drops inside the walls

// ---------- Power bank ----------
bank       = [110, 72, 18];   // Veektomx VT103: 107 x 69 x 15 listed, plus clearance. Lies flat,
                              // ports facing the USB end, leaving ~55mm for the plugs and cables
bank_slot  = [40, 16];        // slot in the USB end wall for charging/cables
bank_slot_z = 6;              // slot bottom, above the floor top

// ---------- ESP32-S3 on screw-terminal adapter (MEASURE) ----------
board      = [88, 74, 23];    // length (along the terminal blocks), width, height with ESP32 plugged in (~20mm measured + margin)
                              // measured from photo 12 Dec 2026: PCB 81x72, terminal blocks overhang to ~86 long
                              // USB-C ports at one short end: they face the USB end wall
tray_t     = 2.4;
tray_fence = 5;               // height of the low fence that keeps the board in place

// ---------- E3F-R2N1 retro-reflective sensor ----------
sensor_d     = 18;            // M18 x 1 thread
sensor_hole  = sensor_d + 0.6;
sensor_z     = 44;            // sensor axis height above the box underside

// ---------- MAX7219 4-in-1 LED matrix (finish unit) (MEASURE) ----------
matrix       = [130, 32, 15]; // length, height, depth LED front to PCB back (all measured 12 Dec 2026)
matrix_pin_gap = 18;          // opening in one post for the header pins and jumper wires
matrix_pin_side = 1;          // 0 = sensor end, 1 = USB end
matrix_z     = 44;            // window centre height above the box underside
window_margin = 1;            // window overlap onto the LED edges

// ---------- Buzzer module (MH-FMD, 12mm buzzer) ----------
buzzer_d     = 12;
buzzer_z     = 40;
buzzer_x     = 30;            // along the back wall, from the sensor end

// ---------- Reflector (MEASURE) ----------
refl         = [60, 40, 8];   // width, height, thickness of the reflector plate

// ---------- Fasteners ----------
m3_hole     = 3.4;
m3_nut_af   = 5.7;  // across flats, with clearance
m3_nut_t    = 2.6;
mount_pitch = 40;   // square bolt pattern joining pole mount to box floor

// ---------- Derived ----------
out_l = in_l + 2*wall;
out_w = in_w + 2*wall;
out_h = in_h + floor_t;
mount_t = 4;                  // pole-mount flange thickness
// Beam height above the top of the pole: the reflector holder copies this.
beam_above_pole = mount_t + sensor_z;
