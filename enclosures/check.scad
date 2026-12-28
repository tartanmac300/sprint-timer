include <gate.scad>
// Clash check: each bought part (stand-in at its real size) against a printed part.
which = 0; against = "base";
module bought(i) inside() {
  if (i==0) translate([bank_o[0], bank_o[1], 0]) cube(bank);
  if (i==1) translate([panel_x, 0, panel_z]) cube([panel[0], panel[2], panel[1]]);
  if (i==2) translate([panel_x+panel[0], 7, 15]) cube([21, 6, 10]);                       // pins + 5 plugs
  if (i==3) { translate([-14, sensor_y, sensor_z]) rotate([0,90,0]) cylinder(d=18, h=76);
              for (x=[-6.4, 0]) translate([x, sensor_y, sensor_z]) rotate([0,90,0]) cylinder(d=23.5, h=4, $fn=6); }
    if (i==4) translate([144.5, 31.5, 0]) cube([29, 64, 17]);                               // switch, measured 64x29x17
  if (i==5) translate([82, 18, 0]) cube([50, 12, 20]);                                    // booster plug
  if (i==6) translate([132, 18, 1]) cube([30, 13, 21]);                                     // splitter socket for booster
  if (i==7) translate([board_c[0]-44, board_c[1]-37, tray_o[2]+tray[2]+standoff_h]) cube([88, 74, 17]);  // adapter + ESP32
  if (i==8) translate([104, board_c[1]-4.5, tray_o[2]+tray[2]+standoff_h+11]) cube([28, 8.5, 5.5]); // board USB-C plug
  if (i==9) { translate([buzzer_x[0], in_w-buzzer_standoff-1.6, buzzer_z-6.5]) cube([32.3, 1.6, 13.1]);
              translate([buzzer_c, in_w-buzzer_standoff, buzzer_z]) rotate([-90,0,0]) cylinder(d=12, h=buzzer_standoff-0.2); }
  if (i==10) translate([144.3, in_w-10, buzzer_z-3]) cube([19, 8, 6]);                      // buzzer plugs
  if (i==11) translate([bank_o[0]+bank[0], 36, box==2 ? 6 : 3.5]) cube([32, 16, 8]);                  // switch cable into bank USB-A
  if (i==12) translate([bank_o[0]+bank[0], 59.5, box==2 ? 6.5 : 4]) cube([26, 12, 7]);                  // charging cable into bank USB-C
  if (i==13) translate([106, 78, 17]) cube([50, 16, 10]);                                 // switch socket + splitter plug
  if (i==14) translate([115, 18, 22]) cube([16, 50, 11]);                                 // splitter socket + board cable plug
  if (i==15) translate([140, 40, 18]) cube([24, 12, 8]);                                  // splitter joint
  if (i==16) translate([30, 55, bank[2]+0.3]) cube([60, 14, 12]);                         // barrel plug + adapter on the bank
  if (i==17) translate([24, board_c[1]-board_pcb[1]/2-13, tray_o[2]+tray[2]+standoff_h+2]) cube([82, 13, 9]);   // jumper plugs and wire bends, front row
  if (i==18) translate([24, board_c[1]+board_pcb[1]/2, tray_o[2]+tray[2]+standoff_h+2]) cube([82, 13, 9]);      // same, back row
}
module printed() {
  if (against=="base") base();
  if (against=="tray") translate([wall+tray_o[0], wall+tray_o[1], floor_t+tray_o[2]]) tray_part();
  if (against=="button") translate([wall+btn_x, wall+in_w, floor_t+btn_z]) push_button();
  if (against=="lid") translate([-(lid_gap+lid_wall), -(lid_gap+lid_wall), out_h-skirt]) lid();
}
intersection() { bought(which); printed(); }
