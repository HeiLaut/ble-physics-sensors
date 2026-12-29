include <BOSL2/std.scad>
include <BOSL2/threading.scad>

// ===== Parameter =====

$fn = 60;

// Ausgabe
assembled   = false;    // Einbauansicht statt Druckanordnung
clip_test   = false;    // Teststück der Rinne mit Stift

// Halter
base_size   = [28, 120, 15];
slot_size   = [13, 60];
axle_y      = 15;
stand_y     = 110;
stand_d     = 10.5;

// Stift
pin_d       = 5;
pin_l       = 27;
pin_stop_d  = 12;
hub_d       = 16;
hub_h       = 3.5;
pin_thread_l = 8;

// Rinne
pin_play    = 0.2;
clip_neck   = 4.7;
clip_open   = 7;
finger_t    = 2.5;
relief_w    = 0.5;
relief_z    = -4.5;

// Encoder-Rad
wheel_d     = 52;
wheel_h     = 4;
slot_count  = 20;
slot_r_in   = 12;
slot_r_out  = wheel_d/2 - 2;

// Gewinde
screw_d     = 10;
screw_pitch = 2;
cut_over    = 0.1;      // Überstand des Innengewindes je Seite beim Ausschneiden


// ===== Halter =====

module base() {
    difference() {
        cuboid(base_size, chamfer=2, except=[TOP,BOTTOM], anchor=FRONT);
        cuboid([slot_size.x, slot_size.y, base_size.z + 0.2],
               chamfer=2, except=[TOP,BOTTOM,FRONT], anchor=FRONT);
        clip_cutout();
        translate([0, stand_y, 0]) {
            cyl(d=stand_d, h=30);
            rotate([-90,0,0])
                threaded_rod(d=screw_d, pitch=screw_pitch, l=10,
                             internal=true, $slop=0.2, anchor=BOTTOM);
        }
    }
}

// Rinne für den Stift mit Engstelle und Entlastungsschlitzen
module clip_cutout() {
    bore_d = pin_d + pin_play;
    top    = base_size.z/2 + 0.1;
    translate([0, axle_y, 0]) rotate([90,0,90])
        linear_extrude(base_size.x + 1, center=true) {
            circle(d=bore_d);
            translate([-clip_neck/2, 0]) square([clip_neck, top]);
            polygon([[-clip_neck/2, 3], [clip_neck/2, 3],
                     [clip_open/2, top], [-clip_open/2, top]]);
            translate([-relief_w/2, relief_z]) square([relief_w, -relief_z]);
            for (side = [0,1]) mirror([side, 0])
                translate([bore_d/2 + finger_t, relief_z])
                    square([relief_w, top - relief_z]);
        }
}

module clip_test_piece() {
    intersection() {
        base();
        translate([slot_size.x/2, axle_y, 0])
            cuboid([20, 20, 20], anchor=LEFT);
    }
}


// ===== Encoder-Rad =====

module wheel() {
    difference() {
        xcyl(d=wheel_d, h=wheel_h)
            attach(RIGHT) cyl(d=hub_d, h=hub_h, anchor=BOTTOM);
        rim_groove();
        encoder_slots();
        left(wheel_h/2 + cut_over)
            threaded_rod(d=screw_d, pitch=screw_pitch, l=wheel_h + hub_h + 2*cut_over,
                         internal=true, $slop=0.2, anchor=BOTTOM, orient=RIGHT);
    }
}

module rim_groove() {
    rotate([0,90,0]) rotate_extrude()
        translate([wheel_d/2 + 2, 0]) scale([1.5, 0.8]) circle(2);
}

module encoder_slots() {
    step = 360/slot_count;
    for (i = [0:slot_count-1])
        left(5) rotate([i*step, 0, 0]) rotate([0,90,0])
            rotate_extrude(angle=step/2)
                translate([slot_r_in, 0]) square([slot_r_out - slot_r_in, 10]);
}

// ===== Stift =====

// Radmitte liegt bei z = 0
module pin() {
    cone_h = (pin_stop_d - pin_d)/2;
    stop_z = -wheel_h/2;
    cyl(d=pin_d, h=pin_l);
    up(stop_z) cyl(d=pin_stop_d, h=0.5, anchor=TOP);
    up(stop_z - 0.5) cyl(d1=pin_d, d2=pin_stop_d, h=cone_h, anchor=TOP);
    up(stop_z)
        threaded_rod(d=screw_d - 0.1, pitch=screw_pitch, l=pin_thread_l,
                     $slop=0.2, anchor=BOTTOM);
}


// ===== Klemmschraube =====

module screw(l=50) {
    d = screw_d;
    difference() {
        union() {
            threaded_rod(d=d-0.1, pitch=screw_pitch, l=l, bevel2=1, anchor=TOP);
            down(l-0.2)
                cuboid([d, d*2, d*1.5], chamfer=2, except=[TOP], anchor=TOP);
        }
        translate([-d/2, 0, 10]) cuboid([2, d*2.5, l*4], anchor=TOP);
    }
}



// ===== Anordnung =====

module print_layout() {
    up(base_size.z/2) base();
    translate([50, 30, wheel_h/2]) rotate([0,-90,0]) wheel();
    translate([35, 80, pin_l/2]) pin();
    translate([0, 130, screw_d/2]) rotate([90,-90,0]) screw(l=10);
}

module assembly() {
    base();
    back(axle_y) {
        wheel();
        xrot(180) rotate([0,90,0]) pin();
    }
}

module test_layout() {
    up(base_size.z/2) clip_test_piece();
    translate([35, axle_y, pin_l/2]) pin();
}

if (clip_test) test_layout();
else if (assembled) assembly();
else print_layout();
