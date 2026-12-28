// Sprint timer gate enclosure, version 2 (21 Dec 2026).
// One box for both gates. Pick a part on the command line, e.g.
//   openscad -D 'part="base"' -o base.stl gate.scad
// Parts: base, lid, tray, pole_mount, reflector_holder,
//        push_button (box 2), test_pole_fit, test_panel_slot, test_panel_length, test_button (box 2), assembly (preview only)
// Add -D box=2 for the second box (see config.scad).
//
// Looking down, sensor end on the left:
//
//   +-------------------------------------------------------------+
//   |  back wall: tray ledge             buzzer + grille          |
//  S|  power bank on the floor,          cable bay: plugs, Y      |U
//   |  board tray on feet above it       splitter, on/off switch  |
//   |  sensor + 12V booster plug along the front channel          |
//   +-------------[ LED panel window + drip visor ]---------------+
//                 front wall

include <config.scad>

part = "assembly";

module rbox(s, r) { hull() for (x = [r, s[0]-r], y = [r, s[1]-r]) translate([x, y, 0]) cylinder(r = r, h = s[2]); }
module inside() { translate([wall, wall, floor_t]) children(); }
module nut_trap(h) { cylinder(d = m3_nut_af / cos(30), h = h, $fn = 6); }
// 45-degree corbel under a block, so it prints without support
module corbel(s, dir) {   // s = [x, y, z] block size; dir = which side touches the wall: "x+", "y-", "y+"...
    hull() {
        translate([0, 0, 0]) cube(s);
        d = dir == "x+" ? [s[0]-eps, 0] : dir == "x-" ? [0, 0] : dir == "y+" ? [0, s[1]-eps] : [0, 0];
        w = (dir == "x+" || dir == "x-") ? [eps, s[1]] : [s[0], eps];
        depth = (dir == "x+" || dir == "x-") ? s[0] : s[1];
        translate([d[0], d[1], -depth]) cube([w[0], w[1], depth]);
    }
}

// ---------------------------------------------------------------- base

module panel_posts() {
    // Two slots, one each side of the window. The panel slides down into them from above,
    // face against the wall, and stands on the slot bottoms. The sensor-end slot is a closed
    // U-channel; the pin-end slot has only its back lip full height and a 3mm stop at the
    // bottom of its end wall, leaving the end open for the pins and cables.
    d = panel[2] + clear;                 // slot depth, front to back
    top = panel_z + panel[1] + 4;
    s = 0.3;                              // end play: the panel ends butt against the slot ends
    // sensor end (its back corner is trimmed round the sensor body behind it)
    difference() {
        translate([panel_x - s - 2, -ov, -ov]) difference() {
            cube([s + 2 + 6, d + 2.4 + ov, top + ov]);
            translate([2, -eps, panel_z + ov]) cube([s + 6 + eps, d + ov, top]);
        }
        translate([0, sensor_y, sensor_z]) rotate([0, 90, 0]) cylinder(d = 18 + 1, h = 40);
    }
    // pin end
    px = panel_x + panel[0];
    translate([px - 6, -ov, -ov]) cube([6 + s + 2, d + ov, panel_z + ov]);                // slot bottom
    translate([px + s, -ov, -ov]) cube([2, d + 2.4 + ov, panel_z + 8 + ov]);              // end stop, 8mm high, below the pins
    translate([px - 10, d, -ov]) cube([10, 2.4, top + ov]);                          // full-height back lip
}

// 30mm tall: a 1mm lip top and bottom and 0.5mm at each end keep the 32mm panel from falling out the front
win = [panel_x + window_margin, panel_z + 1, panel[0] - 2*window_margin, panel[1] - 2];   // x, z, length, height

module window_cut() {
    translate([win[0], -wall - eps, win[1]]) cube([win[2], wall + 2*eps, win[3]]);
}
module window_fins() {
    // break-away supports for the 120mm window bridge: snap them out with pliers
    for (x = [win[0] + 10 : 10 : win[0] + win[2] - 5])
        translate([x - 0.4, -wall, win[1] - eps]) cube([0.8, wall, win[3] - 0.2 + eps]);
}
module visor() {
    // flat top, 45-degree underside starting at the window's top edge, so it prints without support
    v = 8; top = win[1] + win[3] + v;
    translate([win[0] - 2, -wall + ov, 0]) hull() {
        translate([0, -ov - eps, top - v]) cube([win[2] + 4, ov + eps, v]);
        translate([0, -ov - v, top - eps]) cube([win[2] + 4, v, eps]);
    }
}

module bank_stops() {
    translate([-ov, bank_o[1] + 6, -ov]) cube([bank_o[0] - clear + ov, bank[1] - 12, 6 + ov]);    // sensor end
    translate([bank_o[0] + bank[0] + clear, bank_o[1], -ov]) cube([2, bank[1], 2.5 + ov]);    // low lip at the port end
    translate([64, bank_o[1] - 2 - clear, -ov]) cube([36, 2, 8 + ov]);                        // front rail
}

module tray_ledge() {
    d = 4 + back_gap;
    translate([tray_o[0], in_w - d, tray_o[2] - 3]) corbel([tray[0], d + ov, 3], "y+");
}

// outline of the push button on the back wall, centred on the bank's button: x along the wall, y up
module btn_shape(grow = 0) {
    offset(delta = grow) polygon([[-btn[0]/2, -btn[1]/2], [btn[0]/2, -btn[1]/2], [btn[0]/2, btn[1]/2 - btn_cut],
        [btn[0]/2 - btn_cut, btn[1]/2], [-btn[0]/2 + btn_cut, btn[1]/2], [-btn[0]/2, btn[1]/2 - btn_cut]]);
}
module push_button() {
    // As it sits in the box: stem from y = 0 (inside face of the wall) outwards, flange and ridge at y < 0.
    // Prints standing on its bottom edge, so nothing overhangs.
    rotate([90, 0, 0]) translate([0, 0, -(wall + btn_out)]) linear_extrude(wall + btn_out) btn_shape();
    translate([0, -btn_flange[1], 0]) rotate([90, 0, 0]) translate([0, 0, -btn_flange[1] - ov]) linear_extrude(btn_flange[1] + ov) btn_shape();
    translate([-btn[0]/2 - btn_flange[0], -btn_flange[1], -btn[1]/2]) cube([btn[0] + 2*btn_flange[0], btn_flange[1], btn[1] - btn_cut]);
    // ridge, 45 degree sides
    hull() {
        translate([-5, -btn_flange[1] - eps, -2.5]) cube([10, eps, 5]);
        translate([-4, -btn_flange[1] - btn_nub, -1.5]) cube([8, eps, 3]);
    }
}
module btn_hole() {
    translate([btn_x, in_w - eps, btn_z]) rotate([90, 0, 0]) translate([0, 0, -wall - 2*eps]) linear_extrude(wall + 2*eps) btn_shape(btn_fit);
}
module bank_pads() {
    // vertical ribs behind the bank, either side of the push button and at the far end
    for (x = [bank_o[0] + 12, btn_x - 20, btn_x + 11.5]) translate([x, in_w - bank_pad, -ov]) cube([3, bank_pad + ov, bank[2] - 2 + ov]);
}
module box_mark() {
    // "2" on the outside of the back wall, so the two boxes can't be mixed up
    translate([20, in_w + wall - 0.6, 40]) rotate([90, 0, 180]) linear_extrude(1) text("2", size = 12, font = "Liberation Sans:style=Bold", halign = "center");
}

module switch_pocket() {
    // The switch lies rocker-up between a side rail and the end wall. Both ends are open for its
    // cables; the back end has 3.5mm to the wall plus open space above for the cable to bend up.
    s = switch_box;
    translate([s[0], s[1], -ov]) cube([2, s[3] - s[1], pocket_h + ov]);                       // side rail
    for (x = [s[0], s[2] - 8]) translate([x, s[3], -ov]) cube([x == s[0] ? 8 : 8 + ov, 1.6, 4 + ov]);   // back corner stops
}

module buzzer_mount() {
    difference() {
        union() {
            translate([buzzer_hole_x, in_w + ov, buzzer_z]) rotate([90, 0, 0]) cylinder(d = 7, h = buzzer_standoff + ov);
            // 45 deg gusset under the post so it prints without sagging
            hull() {
                translate([buzzer_hole_x - 1.5, in_w - buzzer_standoff + 1, buzzer_z - 3]) cube([3, buzzer_standoff - 1 + ov, 0.1]);
                translate([buzzer_hole_x - 1.5, in_w - 0.1, buzzer_z - 3 - buzzer_standoff + 1]) cube([3, 0.1 + ov, 0.1]);
            }
        }
        translate([buzzer_hole_x, in_w - buzzer_standoff - eps, buzzer_z]) rotate([-90, 0, 0]) cylinder(d = m3_tap, h = buzzer_standoff - 1);
    }
}
module buzzer_grille() {
    for (a = [0:60:359]) translate([buzzer_c + 3.5*cos(a), in_w - eps, buzzer_z + 3.5*sin(a)])
        rotate([-90, 0, 0]) cylinder(d = 2, h = wall + 2*eps, $fn = 16);
    translate([buzzer_c, in_w - eps, buzzer_z]) rotate([-90, 0, 0]) cylinder(d = 2, h = wall + 2*eps, $fn = 16);
}

boss_pos = [[0, in_w - screw_boss, "y+"], [in_l - screw_boss, 0, "y-"]];   // two diagonal corners
module screw_bosses() {
    for (b = boss_pos) translate([b[0], b[1], in_h - 20]) {
        corbel([screw_boss, screw_boss, 20], b[2]);
        // overlap into both walls
        translate([b[0] == 0 ? -ov : 0, b[1] == 0 ? -ov : 0, 0]) cube([screw_boss + ov, screw_boss + ov, 20]);
    }
}
module screw_boss_cuts() {
    for (b = boss_pos) translate([b[0] + screw_boss/2, b[1] + screw_boss/2, 0]) {
        translate([0, 0, in_h - 18]) cylinder(d = m3_hole, h = 18 + eps);
        // nut slot, opening towards the inside of the box
        dir = b[2] == "y+" ? -1 : 1;
        translate([0, 0, nut_z]) rotate([0, 0, 30]) nut_trap(m3_nut_t + clear);
        translate([-(m3_nut_af + clear)/2, dir > 0 ? 0 : -screw_boss, nut_z]) cube([m3_nut_af + clear, screw_boss, m3_nut_t + clear]);
    }
}

// teardrop hole along x, so the top of the sensor hole prints without support
module teardrop_x(d, h) {
    rotate([0, 90, 0]) hull() { cylinder(d = d, h = h); translate([-d/2/sqrt(2)*sqrt(2), 0, 0]) rotate([0,0,45]) cube([d/2, d/2, h]); }
}

module base() {
    difference() {
        union() {
            difference() {
                rbox([out_l, out_w, out_h], corner_r);
                translate([wall, wall, floor_t]) cube([in_l, in_w, in_h + eps]);
            }
            inside() visor();
            inside() {
                panel_posts(); bank_stops(); tray_ledge(); switch_pocket();
                buzzer_mount(); screw_bosses();
                if (box == 2) bank_pads();
            }
        }
        inside() {
            window_cut();
            buzzer_grille();
            screw_boss_cuts();
            if (box == 2) { btn_hole(); box_mark(); }
            translate([-wall - eps, sensor_y, sensor_z]) teardrop_x(sensor_hole, wall + 2*eps);
            // drain holes under the LED panel, where any rain through the window ends up
            for (x = [20, 120]) translate([x, 7, -floor_t - eps]) cylinder(d = 3, h = floor_t + 2*eps);
            // pole-mount bolt holes
            for (dx = [-1, 1], dy = [-1, 1])
                translate([mount_c[0] + dx*mount_pitch[0]/2, mount_c[1] + dy*mount_pitch[1]/2, -floor_t - eps])
                    cylinder(d = m3_hole, h = floor_t + 2*eps);
        }
    }
    inside() window_fins();
}

// ---------------------------------------------------------------- lid
lid_l = out_l + 2*(lid_gap + lid_wall);
lid_w = out_w + 2*(lid_gap + lid_wall);
lid_o = lid_wall + lid_gap + wall;     // lid edge to box inside

module lid() {
    // modelled the way up it sits on the box, skirt bottom at z = 0
    difference() {
        union() {
            translate([0, 0, skirt]) rbox([lid_l, lid_w, lid_top], corner_r + lid_wall);
            difference() {
                rbox([lid_l, lid_w, skirt + eps], corner_r + lid_wall);
                translate([lid_wall, lid_wall, -eps]) rbox([out_l + 2*lid_gap, out_w + 2*lid_gap, skirt + 3*eps], corner_r + lid_gap);
            }
            translate([lid_o, lid_o, skirt]) {
                // posts that press the tray's corners
                h = in_h - (tray_o[2] + tray[2]) - 0.3;
                for (p = [[16, 18, 4, 4], [110, 18, 4, 4], [16, 95, 4, 3], [110, 95, 4, 3]])
                    translate([p[0], p[1], -h]) cube([p[2], p[3], h + ov]);
                // two stubs that rest on the LED panel's top edge, either side of the board's jumper plugs.
                // The slot lips behind the panel stop it tipping back.
                rh = in_h - (panel_z + panel[1]) - 0.3;
                for (x = [9, 113]) translate([x, 4, -rh]) cube([10, 5, rh + ov]);
            }
        }
        // thumb-screw holes
        for (b = boss_pos) translate([lid_o + b[0] + screw_boss/2, lid_o + b[1] + screw_boss/2, skirt - eps])
            cylinder(d = thumb_screw, h = lid_top + 2*eps);
        // "2" on the underside of the lid
        if (box == 2) translate([lid_l/2, lid_w/2, skirt - eps]) linear_extrude(0.6) mirror([1, 0]) text("2", size = 14, font = "Liberation Sans:style=Bold", halign = "center", valign = "center");
    }
}

// ---------------------------------------------------------------- tray
module tray_part() {
    // In box coordinates relative to the tray corner: plate at z 0..tray_t, feet hanging below
    // that stand on the power bank. The board sits on 4 printed spacers (see tray_spacers)
    // with M3 x 12 screws through the board and spacer, and a nut in a trap under the tray.
    hx = board_c[0] - tray_o[0]; hy = board_c[1] - tray_o[1];
    fh = tray_o[2] - bank[2] - 0.4;
    difference() {
        union() {
            cube(tray);
            for (f = tray_feet) translate([f[0] - tray_o[0], f[1] - tray_o[1], -fh]) cube([6, 6, fh + eps]);
        }
        for (dx = [-1, 1], dy = [-1, 1]) translate([hx + dx*board_holes[0]/2, hy + dy*board_holes[1]/2, -eps]) {
            cylinder(d = m3_hole, h = tray[2] + 2*eps);
            rotate([0, 0, 30]) nut_trap(1.4);
        }
        // finger hole to lift the tray out, and wire slots at each side
        translate([hx, hy, -eps]) cylinder(d = 16, h = tray[2] + 2*eps);
        for (y = [4, tray[1] - 4 - 4]) translate([tray[0]/2 - 20, y, -eps]) cube([40, 4, tray[2] + 2*eps]);
    }
}
module tray_spacers() {
    for (i = [0:3]) translate([i*10, 0, 0]) difference() {
        cylinder(d = 6.5, h = standoff_h);
        translate([0, 0, -eps]) cylinder(d = m3_hole, h = standoff_h + 2*eps);
    }
}
module tray_print() {
    // printed upside down: plate flat on the bed, feet pointing up; spacers alongside
    translate([0, tray[1], tray[2]]) rotate([180, 0, 0]) tray_part();   // turned over, not mirrored
    translate([10, -10, 0]) tray_spacers();
}

// ---------------------------------------------------------------- pole parts
socket_id = pole_d + pole_fit;
socket_od = socket_id + 2*socket_wall;

module socket_tube(depth = socket_depth) {
    difference() {
        union() {
            cylinder(d = socket_od, h = depth);
            hull() { translate([socket_od/2 - 2, -5, 8]) cube([6, 10, 12]); translate([socket_od/2 - 2, -5, 4]) cube([2, 10, 1]); }   // 45 deg underside
        }
        translate([0, 0, -eps]) cylinder(d = socket_id, h = depth + 2*eps);
        translate([0, 0, -eps]) cylinder(d1 = socket_id + 2, d2 = socket_id, h = 2);
        translate([0, 0, 14]) rotate([0, 90, 0]) cylinder(d = m3_hole, h = socket_od);
        translate([socket_od/2 + 0.5, 0, 14]) rotate([0, 90, 0]) rotate([0, 0, 30]) nut_trap(m3_nut_t);
        translate([socket_od/2 + 0.5, -m3_nut_af/2, 14]) cube([m3_nut_t, m3_nut_af, 10]);
    }
}

module pole_mount() {
    // flange down; bolts to the box floor with 4x M3 x 10 (heads inside the box, nuts in the flange)
    f = [mount_pitch[0] + 14, mount_pitch[1] + 14];
    difference() {
        union() {
            translate([-f[0]/2, -f[1]/2, 0]) rbox([f[0], f[1], mount_t], 4);
            translate([0, 0, mount_t - ov]) socket_tube();
        }
        for (dx = [-1, 1], dy = [-1, 1]) translate([dx*mount_pitch[0]/2, dy*mount_pitch[1]/2, -eps]) {
            cylinder(d = m3_hole, h = mount_t + 2*eps);
            translate([0, 0, -eps]) nut_trap(m3_nut_t + eps);   // on the face against the box floor: clear of the tube, prints on the bed
        }
        // the pole runs right up to the flange
        translate([0, 0, -eps]) cylinder(d = socket_id, h = mount_t + 2*eps);
    }
}

module reflector_holder() {
    // Socket down. A plate rises from it; the reflector's tab bolts to the plate with
    // 2x M4 bolts through vertical slots, so its height can be set to the beam.
    tab_c = beam_above_pole + refl[1]/2 + refl_tab/2;      // tab centre above the pole top
    pw = refl[0] + 10; pt = 4;
    py = socket_od/2 - 1;                                   // plate front face sits just outside the tube
    union() {
        socket_tube();
        // roof over the bore: a 45 degree cone, so nothing bridges the 34mm hole
        translate([0, 0, socket_depth - ov]) difference() {
            cylinder(d = socket_od, h = socket_id/2 + mount_t + ov);
            translate([0, 0, -eps]) cylinder(d1 = socket_id, d2 = 0, h = socket_id/2);
        }
        // 45 degree flare from the tube out to the plate wings and gussets
        difference() { intersection() {
            fr = sqrt(pow(pw/2, 2) + pow(socket_od/2, 2)) - (socket_od - 1)/2 + 1;   // flare reach out to the plate corners
            translate([0, 0, socket_depth - ov - fr]) cylinder(d1 = socket_od - 1, d2 = socket_od - 1 + 2*(fr + 2), h = fr + 2);
            translate([-pw/2, -socket_od/2, 0]) cube([pw, socket_od/2 + py, socket_depth + ov]);
        } translate([0, 0, -eps]) cylinder(d = socket_id, h = socket_depth + ov + 2*eps); }
        translate([0, 0, socket_depth - ov]) difference() {
            translate([-pw/2, py - pt, 0]) cube([pw, pt, mount_t + tab_c + 12]);
            for (x = [-refl_slots/2, refl_slots/2]) hull() for (z = [tab_c - 6, tab_c + 6])
                translate([x, py + eps, mount_t + z]) rotate([90, 0, 0]) cylinder(d = 4.4, h = pt + 2*eps);
        }
        // gussets behind the plate
        for (x = [-pw/2, pw/2 - 3]) translate([x, 0, socket_depth - ov])
            hull() { translate([0, py - pt, 0]) cube([3, pt, 30]); translate([0, -socket_od/2 + 2, 0]) cube([3, 1, 1]); }
    }
}

// ---------------------------------------------------------------- test pieces
module test_pole_fit() { socket_tube(22); }
module test_panel_length() {
    // the bottom of the whole LED slot, both ends: lay the panel in to check its length and depth
    intersection() {
        base();
        translate([wall + panel_x - 4, -1, 0]) cube([panel[0] + 10, wall + 20, floor_t + panel_z + 10]);
    }
}
module test_button() {
    // the piece of back wall round the push button, with the two ribs and a strip of floor
    intersection() {
        base();
        translate([wall + btn_x - 24, wall + in_w - 14, 0]) cube([42, 30, floor_t + 20]);
    }
}
module test_panel_slot() {
    // one end of the LED panel slot plus a strip of window: drop the panel end in to check the fit
    intersection() {
        base();
        translate([wall + panel_x + panel[0] - 20, -10, 0]) cube([30, wall + 30, floor_t + panel_z + panel[1] + 6]);
    }
}

// ---------------------------------------------------------------- preview with stand-ins
module standins() {
    inside() {
        color("dimgray") translate([bank_o[0], bank_o[1], 0]) cube(bank);
        color("darkred") translate([panel_x, 0, panel_z]) cube([panel[0], panel[2], panel[1]]);
        color("silver") translate([-14, sensor_y, sensor_z]) rotate([0, 90, 0]) cylinder(d = 18, h = 76);
        color("black") translate([144.5, 31.5, 0]) cube([29, 64, 17]);           // switch
        color("deeppink") translate([82, 18, 0]) cube([50, 12, 20]);           // booster plug
        color("deeppink") translate([132, 18, 1]) cube([30, 13, 10]);          // splitter socket
        color("green") translate([board_c[0] - 44, board_c[1] - 36, tray_o[2] + tray[2] + standoff_h]) cube([88, 72, 17]);
        color("gold") translate([buzzer_x[0], in_w - buzzer_standoff - 1.6, buzzer_z - 6.5]) cube([32.3, 1.6, 13.1]);
    }
}
module assembly() {
    color("orange") base();
    color("skyblue") translate([wall + tray_o[0], wall + tray_o[1], floor_t + tray_o[2]]) tray_part();
    standins();
    color("white", 0.6) translate([-(lid_gap + lid_wall), -(lid_gap + lid_wall), out_h - skirt + 30]) lid();
    if (box == 2) color("red") translate([wall + btn_x, wall + in_w, floor_t + btn_z]) push_button();
    color("gray") translate([wall + mount_c[0], wall + mount_c[1], 0]) mirror([0, 0, 1]) pole_mount();
}

if (part == "none") ;
else if (part == "base") base();
else if (part == "lid") translate([0, lid_w, skirt + lid_top]) rotate([180, 0, 0]) lid();   // turned over, not mirrored
else if (part == "tray") tray_print();
else if (part == "pole_mount") pole_mount();
else if (part == "reflector_holder") reflector_holder();
else if (part == "push_button") translate([0, 0, btn[1]/2]) push_button();
else if (part == "test_button") test_button();
else if (part == "test_panel_length") test_panel_length();
else if (part == "test_pole_fit") test_pole_fit();
else if (part == "test_panel_slot") test_panel_slot();
else assembly();
