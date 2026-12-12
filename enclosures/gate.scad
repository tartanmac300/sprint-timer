// Sprint timer gate enclosures (start + finish) and reflector holder.
//
// Pick a part on the command line, e.g.
//   openscad -D 'part="base"' -D 'finish=true' -o base_finish.stl gate.scad
// Parts: base, lid, tray, pole_mount, reflector_holder, assembly (preview only)
//
// Layout (looking down, sensor end on the left):
//
//   +--------------------------------------------------+
//   | sensor ->)       buzzer grille (back wall)        |
//  S|                              [ESP32 on tray]      |U  U = USB/charging slot
//   |   power bank on the floor, tray above it          |
//   +--------[ LED matrix window, finish only ]--------+
//              front wall (faces the start line)

include <config.scad>

part   = "assembly";
finish = true;      // true: finish unit (LED matrix window); false: start unit

// Status LED: the board's onboard RGB LED shows through a thin spot in the lid.
led_spot   = true;
led_spot_d = 10;
led_skin   = 0.6;   // lid thickness left over the LED (light passes, rain doesn't)
// LED position, in box inside coordinates (x from sensor end, y from front wall).
// On the S3 KIT board the RGB LED is about 24mm in from the USB end, near the middle.
led_xy     = [in_l - 3 - 3 - 24, in_w - 3 - board[1]/2];

eps = 0.01;

// ---------------------------------------------------------------- helpers
module rounded_box(size, r = 3) {
    hull() for (x = [r, size[0]-r], y = [r, size[1]-r])
        translate([x, y, 0]) cylinder(r = r, h = size[2]);
}

module hex_nut_trap(depth) {
    cylinder(d = m3_nut_af / cos(30), h = depth, $fn = 6);
}

// ---------------------------------------------------------------- base
// Matrix window x range (inside coordinates)
mx0 = (in_l - matrix[0]) / 2;

module display_rails() {
    // Two U-channel posts, floor to window top, on the inside of the front wall.
    // The module drops in from above with its LEDs against the wall; the posts'
    // lips hold the PCB edges and the closed channel bottoms carry it.
    // The power bank sits against the back wall, behind these posts.
    top = matrix_z + matrix[1]/2 + 3;
    slot_z = matrix_z - matrix[1]/2;
    d = matrix[2] + clear;
    for (side = [0, 1]) {
        x = side == 0 ? mx0 - 4 : mx0 + matrix[0];
        translate([wall + x, wall, floor_t]) difference() {
            cube([4, d + 2.4, top - floor_t]);
            translate([side == 0 ? 2 : -eps, -eps, slot_z - floor_t])
                cube([2 + eps, d, top]);
            // opening right through the post, from below the header pins to the top
            if (side == matrix_pin_side)
                translate([-eps, -eps, matrix_z - matrix_pin_gap/2 - floor_t])
                    cube([4 + 2*eps, d + 2.4 + eps, top]);   // open to the top: no overhang
        }
        // lip behind the PCB edge (split around the pin opening)
        translate([wall + (side == 0 ? x + 2 : x - 3), wall + d, floor_t]) difference() {
            cube([5, 2.4, top - floor_t]);
            if (side == matrix_pin_side)
                translate([-eps, -eps, matrix_z - matrix_pin_gap/2 - floor_t])
                    cube([5 + 2*eps, 2.4 + 2*eps, top]);
        }
    }
}

module display_cut() {
    // window through the front wall, slightly smaller than the LED area
    translate([wall + mx0 + window_margin, -eps,
               matrix_z - matrix[1]/2 + window_margin])
        cube([matrix[0] - 2*window_margin, wall + 2*eps,
              matrix[1] - 2*window_margin]);
}

module visor() {
    // 45-degree hood over the window: sheds drizzle, cuts glare, prints without support
    v = 8;
    translate([wall + mx0 - 2, 0, matrix_z + matrix[1]/2 + 1 - v])
        rotate([0, 90, 0]) linear_extrude(matrix[0] + 4)
            polygon([[0, 0], [-v, 0], [-v, -v]]);   // flat top, 45-degree underside
}

module buzzer_grille() {
    for (a = [0:60:359]) translate([wall + buzzer_x + 3.5*cos(a), out_w + eps,
                                    buzzer_z + 3.5*sin(a)])
        rotate([90, 0, 0]) cylinder(d = 2, h = wall + 2*eps, $fn = 16);
    translate([wall + buzzer_x, out_w + eps, buzzer_z])
        rotate([90, 0, 0]) cylinder(d = 2, h = wall + 2*eps, $fn = 16);
}

module buzzer_ring() {
    // the buzzer pushes into this ring, facing the grille
    translate([wall + buzzer_x, out_w - wall, buzzer_z]) rotate([90, 0, 0])
        difference() {
            cylinder(d = buzzer_d + clear + 3.2, h = 5);
            translate([0, 0, -eps]) cylinder(d = buzzer_d + clear, h = 5 + 2*eps);
        }
}

module tray_ledges() {
    // L-shaped ledges on the back wall and USB end wall that carry the tray
    z = floor_t + bank[2] + 2;
    tl = board[0] + 6; tw = board[1] + 6;
    translate([wall + in_l - tl, wall + in_w - 3, z - 3]) ledge(tl);
    translate([wall + in_l - 3, wall + in_w - tw, z - 3]) ledge_y(tw);
}
module ledge(l)   { hull() { cube([l, 3, 3]); translate([0, 3, -3]) cube([l, eps, 3]); } }
module ledge_y(l) { hull() { cube([3, l, 3]); translate([3, 0, -3]) cube([eps, l, 3]); } }

module snap_dimples() {
    // shallow dimples the lid bumps click into, mid-way along each long wall
    for (y = [-eps, out_w + eps]) translate([out_l/2, y, out_h - skirt/2])
        sphere(d = 2.4, $fn = 24);
}

module base() {
    difference() {
        union() {
            difference() {
                rounded_box([out_l, out_w, out_h], 3);
                translate([wall, wall, floor_t]) cube([in_l, in_w, in_h + eps]);
            }
            if (finish) { display_rails(); visor(); }
            buzzer_ring();
            tray_ledges();
        }
        // sensor through the end wall (clamp with the two M18 nuts)
        translate([-eps, out_w/2, sensor_z]) rotate([0, 90, 0])
            cylinder(d = sensor_hole, h = wall + 2*eps);
        // charging / cable slot in the USB end wall
        translate([out_l - wall - eps, wall + in_w - 1 - bank[1]/2 - bank_slot[0]/2, floor_t + bank_slot_z])
            cube([wall + 2*eps, bank_slot[0], bank_slot[1]]);
        if (finish) display_cut();
        buzzer_grille();
        snap_dimples();
        // pole-mount bolt holes
        for (dx = [-1, 1], dy = [-1, 1])
            translate([out_l/2 + dx*mount_pitch/2, out_w/2 + dy*mount_pitch/2, -eps])
                cylinder(d = m3_hole, h = floor_t + 2*eps);
        // condensation drain holes
        for (p = [[wall + 6, wall + 6], [out_l - wall - 6, wall + 6]])
            translate([p[0], p[1], -eps]) cylinder(d = 3, h = floor_t + 2*eps);
    }
}

// ---------------------------------------------------------------- lid
lid_l = out_l + 2*(lid_gap + lid_wall);
lid_w = out_w + 2*(lid_gap + lid_wall);

module lid() {
    // modelled the way up it sits on the box; render.sh flips it to print
    difference() {
        union() {
            translate([0, 0, skirt]) rounded_box([lid_l, lid_w, lid_top], 3 + lid_wall);
            difference() {
                rounded_box([lid_l, lid_w, skirt + eps], 3 + lid_wall);
                translate([lid_wall, lid_wall, -eps])
                    rounded_box([out_l + 2*lid_gap, out_w + 2*lid_gap, skirt + 3*eps], 3 + lid_gap);
            }
            // locating rim that drops just inside the box walls
            translate([lid_wall + lid_gap + wall + lid_gap,
                       lid_wall + lid_gap + wall + lid_gap, skirt - plug])
                difference() {
                    cube([in_l - 2*lid_gap, in_w - 2*lid_gap, plug + eps]);
                    translate([1.6, 1.6, -eps])
                        cube([in_l - 2*lid_gap - 3.2, in_w - 2*lid_gap - 3.2, plug + 3*eps]);
                }
        }
        if (led_spot)
            translate([lid_wall + lid_gap + wall + led_xy[0],
                       lid_wall + lid_gap + wall + led_xy[1], skirt - eps])
                cylinder(d = led_spot_d, h = lid_top - led_skin + eps);
    }
    // snap bumps on the inside of the skirt
    for (y = [lid_wall, lid_w - lid_wall])
        translate([lid_l/2, y, skirt/2]) intersection() {
            sphere(d = 2.0 + 2*lid_gap, $fn = 24);
            translate([-2, y == lid_wall ? 0 : -2, -2]) cube([4, 2, 4]);
        }
}

// ---------------------------------------------------------------- tray
module tray() {
    tl = board[0] + 6; tw = board[1] + 6;
    difference() {
        union() {
            cube([tl, tw, tray_t]);
            // fence around the board
            difference() {
                cube([tl, tw, tray_t + tray_fence]);
                translate([1.6, 1.6, tray_t]) cube([tl - 3.2, tw - 3.2, tray_fence + eps]);
                // gaps in the fence for wires
                translate([tl/2 - 12, -eps, tray_t]) cube([24, tw + 2*eps, tray_fence + eps]);
                translate([-eps, tw/2 - 12, tray_t]) cube([tl + 2*eps, 24, tray_fence + eps]);
            }
        }
        // cable-tie slots
        for (x = [10, tl - 14], y = [8, tw - 12])
            translate([x, y, -eps]) cube([4, 2.5, tray_t + 2*eps]);
        // finger hole to lift the tray out
        translate([tl/2, tw/2, -eps]) cylinder(d = 16, h = tray_t + 2*eps);
    }
}

// ---------------------------------------------------------------- pole socket
socket_id = pole_d + pole_fit;
socket_od = socket_id + 2*socket_wall;

module socket_tube() {
    // open-ended tube with an M3 thumb-screw boss and a lead-in chamfer
    difference() {
        union() {
            cylinder(d = socket_od, h = socket_depth);
            translate([socket_od/2 - 2, -5, 8]) cube([6, 10, 12]);
        }
        translate([0, 0, -eps]) cylinder(d = socket_id, h = socket_depth + 2*eps);
        translate([0, 0, -eps]) cylinder(d1 = socket_id + 2, d2 = socket_id, h = 2);
        // M3 thumb screw + captive nut
        translate([0, 0, 14]) rotate([0, 90, 0]) cylinder(d = m3_hole, h = socket_od);
        translate([socket_od/2 + 0.5, 0, 14]) rotate([0, 90, 0]) rotate([0, 0, 30])
            hex_nut_trap(m3_nut_t);
        translate([socket_od/2 + 0.5, -m3_nut_af/2, 14]) cube([m3_nut_t, m3_nut_af, 10]);
    }
}

module pole_mount() {
    // Modelled flange-down. The flange bolts to the box floor with 4x M3 x 10.
    f = mount_pitch + 14;
    difference() {
        union() {
            translate([-f/2, -f/2, 0]) rounded_box([f, f, mount_t], 4);
            translate([0, 0, mount_t]) socket_tube();
            // gussets
            for (a = [45:90:359]) rotate([0, 0, a])
                translate([socket_od/2 - 1, -1.2, mount_t])
                    rotate([90, 0, 0]) translate([0, 0, -2.4])
                    linear_extrude(2.4) polygon([[0, 0], [f*0.6 - socket_od/2, 0], [0, 14]]);
        }
        for (dx = [-1, 1], dy = [-1, 1])
            translate([dx*mount_pitch/2, dy*mount_pitch/2, -eps]) {
                cylinder(d = m3_hole, h = mount_t + 2*eps);
                translate([0, 0, mount_t - m3_nut_t]) hex_nut_trap(m3_nut_t + eps);
            }
    }
}

// ---------------------------------------------------------------- reflector holder
module reflector_holder() {
    // Same socket, then a cradle that holds the reflector at the sensor's beam height.
    // The reflector slides in from the top; the lips hold it at the front.
    fw = refl[0] + 2*(clear + 3);
    fd = refl[2] + clear + 2*2.4;
    centre = beam_above_pole;              // reflector centre above the pole top
    union() {
        socket_tube();
        translate([0, 0, socket_depth]) cylinder(d = socket_od, h = mount_t);
        // column up to the cradle
        bottom = centre - refl[1]/2 - mount_t;
        translate([-fd/2, -fd/2, socket_depth])
            cube([fd, fd, mount_t + bottom]);
        translate([-fw/2, -fd/2, socket_depth + mount_t + bottom - 2.4])
        difference() {
            cube([fw, fd, refl[1] + 2.4 + 2.4]);
            // reflector slot
            translate([3, 2.4, 2.4]) cube([refl[0] + 2*clear, refl[2] + clear, refl[1] + 10]);
            // open front, leaving 4mm lips
            translate([3 + 4, -eps, 2.4]) cube([refl[0] + 2*clear - 8, 2.4 + 2*eps, refl[1] + 10]);
        }
    }
}

// ---------------------------------------------------------------- preview
module assembly() {
    color("orange", 0.9) base();
    color("white", 0.5)
        translate([-(lid_gap + lid_wall), -(lid_gap + lid_wall), out_h - skirt + 0.5 + 25])
            lid();
    color("green") translate([wall + in_l - board[0] - 6, wall + in_w - board[1] - 6,
                              floor_t + bank[2] + 2]) tray();
    color("dimgray", 0.6) translate([wall + 2, wall + in_w - bank[1] - 1, floor_t]) cube(bank);
    color("gray") translate([out_l/2, out_w/2, 0]) mirror([0, 0, 1]) pole_mount();
    color("silver") translate([-30, out_w/2, sensor_z]) rotate([0, 90, 0])
        cylinder(d = sensor_d, h = 60);
}

if (part == "base")                  base();
else if (part == "lid")              translate([0, 0, skirt + lid_top]) mirror([0, 0, 1]) lid();
else if (part == "tray")             tray();
else if (part == "pole_mount")       pole_mount();
else if (part == "reflector_holder") reflector_holder();
else                                 assembly();
