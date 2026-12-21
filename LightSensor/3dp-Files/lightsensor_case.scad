/*
  Case for phyphox light sensor (Adafruit TSL2591, STEMMA QT)
  Versions for Seeed XIAO ESP32-C3 and Lolin32 Lite

  Created by: Heinrich Lauterbach
  License: CC-BY-SA
  This file is licensed under the Creative Commons Attribution-ShareAlike 4.0 International License.
  To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/4.0/

  needs BOSL2 library
  download BOSL2 to your libraries folder via:

  https://github.com/BelfrySCAD/BOSL2

  needs Case2.scad (in the libraries folder as CASE/Case2.scad)
  https://github.com/HeiLaut/ble-physics-sensors/blob/main/CASE/Case2.scad
*/

include<BOSL2/std.scad>
include<CASE/Case2.scad>

board = "xiao";   // [xiao, lolin]

// view = alle Teile zur Ansicht, print = alle Teile druckfertig auf der Platte,
// sonst ein einzelnes Teil druckfertig
mode = "print";    // [view, print, bottom, top, sensorplate, backplate, switchclip, xiaotest]
sidewalltext = "Licht";

// ---- TSL2591-Board (nachmessen) ----
tsl       = [25.4, 17.8];  // Platine [Breite, Hoehe] (Adafruit 1" x 0.7")
tsl_holes = [20.32, 12.7]; // Lochabstand [x, z]
tsl_stand = 3.5;           // Abstand Platine <-> Platte (STEMMA-Buchsen zeigen zur Platte)
screw_d   = 2;             // Loch fuer die Schraube (wie bei den Lolin-Halterungen)
tsl_chip  = [0, 0];        // Lage des Chips relativ zur Platinenmitte [x, z]
window_d  = 4;             // Fenster vor dem Chip

// ---- XIAO ESP32-C3 (nachmessen) ----
xiao      = [17.8, 21];    // Platine [Breite, Laenge]
xiao_pcb  = 1.2;           // Platinendicke
xiao_sup  = 3;             // Hoehe der Auflage (darunter Platz fuer Akkukabel)
usb_over  = 1.2;           // USB-C-Buchse steht ueber die Platinenkante
usb_h     = 3.2;           // Hoehe der USB-C-Buchse
snap_l    = 3.6;           // Laenge der Rastwaende an den Ecken
stop_h    = 2;             // Anschlag am Antennen-Ende steht so weit ueber die Platine
stop_w    = 14;            // Breite des Anschlags am Antennen-Ende (aussen)
stop_gap  = 4;             // Luecke in der Mitte fuer die Antenne
thread_y  = -9.5;          // Lage des Stativgewindes (zwischen XIAO und Sensorplatte)
snap_dz   = 0.45;          // Hoehe der Zylindermitte ueber der Platinenoberkante (getestet: 0.45 sitzt fest; 0.7 zu locker, -0.3 brach ab)

// ---- Gehaeuse ----
xiao_size  = [32, 50, 28];
xiao_tsl_h = 13;           // Hoehe der Sensormitte ueber dem Boden
xiao_switch_h = 19.5;      // Hoehe der Schaltermitte ueber dem Boden
lolin_size = [40, 53, 35];
lolin_tsl_h = 24;
lolin_switch_h = 24.5;     // wie beim Laser-Gehaeuse (switchpos [0, 7])
lolinspace = 9;
lolinx = -4;
cut = 6;                   // cutheight bei der Lolin-Version wie beim Laser-Gehaeuse
rib_h = 5;                 // Steg im Deckel quer zwischen den Seitenwaenden (gegen Aufbiegen)
rib_w = 1.2;

size  = board == "xiao" ? xiao_size : lolin_size;
tsl_h = board == "xiao" ? xiao_tsl_h : lolin_tsl_h;
x = size[0];
y = size[1];
z = size[2];
wall = 2;

// Hoehe ueber dem Gehaeuseboden -> z-Koordinate im Teil "plate" (Case2: Boden bei z = -12)
function pz(h) = h - 12;

if(mode == "view"){
   bottom();
   up(40)top();
   fwd(45)sensorplate();
   back(45)backplate();
   right(45)case(size, part="switchclip");
}
if(mode == "print"){
   gap = 6;
   left(x/2+wall+gap/2)print_part("bottom");
   right(x/2+wall+gap/2)print_part("top");
   fwd(y/2+2*wall+gap+z/2+1)print_part("sensorplate");
   back(y/2+2*wall+gap+z/2+1)print_part("backplate");
   right(x+2*wall+gap+18)print_part("switchclip");
}
if(mode == "xiaotest")xiao_cradle_test();
if(mode != "view" && mode != "print" && mode != "xiaotest")print_part(mode);

// Teile in Drucklage, auf z = 0 und mittig
module print_part(p){
   if(p == "bottom")up(wall)bottom();
   if(p == "top")up(wall)xrot(180)top();                         // Deckel nach unten
   if(p == "sensorplate")back(z/2-12)xrot(90)sensorplate();       // Aussenseite nach unten
   if(p == "backplate")back(z/2-12)xrot(90)backplate();
   if(p == "switchclip")case(size, part="switchclip");
}


// ================= Sensorplatte (vorne) =================
// Das TSL-Board wird mit dem Chip zur Platte auf vier Abstandshalter geschraubt.
module sensorplate(){
   difference(){
      union(){
         case(size, part="plate", lolinspace=lolinspace, lolinx=lolinx);
         for(i=[-1,1], k=[-1,1])
            translate([i*tsl_holes[0]/2, wall-0.01, pz(tsl_h)+k*tsl_holes[1]/2])
               ycyl(d=5, h=tsl_stand, anchor=FRONT);
      }
      // Fenster mit Fase aussen
      translate([tsl_chip[0], 0, pz(tsl_h)+tsl_chip[1]]){
         ycyl(d=window_d, h=20);
         back(0.01)ycyl(d1=window_d+3, d2=window_d, h=1.5, anchor=BACK);
      }
      // Schraubloecher, aussen bleibt 1 mm stehen
      for(i=[-1,1], k=[-1,1])
         translate([i*tsl_holes[0]/2, 1, pz(tsl_h)+k*tsl_holes[1]/2])
            ycyl(d=screw_d, h=wall+tsl_stand, anchor=FRONT);
   }
}


// ================= Rueckplatte =================
module backplate(){
   if(board == "xiao"){
      difference(){
         case(size, part="plate", lolin32lite=false, switch=1, switchpos=[0, xiao_switch_h-z/2]);
         translate([0, 0, pz(xiao_sup+xiao_pcb+usb_h/2)])
            cuboid([11, 10, 4.5], rounding=1, except=[FRONT,BACK]);
      }
   } else {
      case(size, part="plate", lolinspace=lolinspace, lolinx=lolinx, usbC=1, switch=1,
           switchpos=[0, lolin_switch_h-z/2]);
   }
}


// ================= Unterteil =================
module bottom(){
   if(board == "xiao"){
      // Gewinde wie in Case2 (thread=true), aber vor dem XIAO statt in der Mitte
      difference(){
         case(size, part="bottom", lolin32lite=false, embosstext=sidewalltext);
         translate([0, thread_y, 0])cuboid([13, 13, 15], rounding=2, except=[TOP,BOTTOM]);
      }
      translate([0, thread_y, -wall])rodmount();
      xiao_cradle();
   } else {
      case(size, part="bottom", lolin32lite=true, lolinspace=lolinspace, lolinx=lolinx,
           thread=true, cutheight=cut, embosstext=sidewalltext);
   }
}

// Halterung fuer den XIAO, USB-Buchse zeigt nach +y (Rueckplatte).
// Rastung wie lolinsnap in Case2.scad: duenne Wand mit liegendem Zylinder oben,
// an den vier Ecken (zwischen Ecke und erstem Pin). Platine von oben eindruecken.
// Testdruck: nur die XIAO-Halterung auf einer duennen Platte
module xiao_cradle_test(base = 1.5){
   ye = y/2 - usb_over - 0.3;
   ya = ye - xiao[1];
   up(base)fwd((ya+ye)/2){
      down(base)back((ya+ye)/2)cuboid([xiao[0]+10, xiao[1]+6, base], rounding=1, except=[TOP,BOTTOM], anchor=BOTTOM);
      xiao_cradle();
   }
}

module xiao_cradle(){
   ye = y/2 - usb_over - 0.3;      // Platinenkante am USB-Ende
   ya = ye - xiao[1];              // Platinenkante am Antennen-Ende
   zt = xiao_sup + xiao_pcb;       // Oberkante Platine
   // Auflagen an den kurzen Enden (Mitte frei fuer Kabel unter der Platine)
   for(yy=[ya, ye-2])translate([0, yy, 0])cuboid([11, 2, xiao_sup], anchor=FRONT+BOTTOM);
   // Anschlag am Antennen-Ende (am USB-Ende haelt die Rueckplatte)
   // in der Mitte eine Luecke fuer das Antennenkabel
   for(i=[-1,1])translate([i*(stop_gap+stop_w)/4, 0, 0]){
      translate([0, ya-0.1, 0])cuboid([(stop_w-stop_gap)/2, 1.2, zt+stop_h], anchor=BACK+BOTTOM);
      translate([0, ya-1.3, 0])cuboid([(stop_w-stop_gap)/2, 1.3, xiao_sup], anchor=FRONT+BOTTOM);   // Verbindung zur Auflage
   }
   // Rastwaende
   for(i=[-1,1], yy=[ya, ye-snap_l])
      translate([i*(xiao[0]/2+0.6), yy, 0])
         cuboid([1.2, snap_l, zt+snap_dz], anchor=BOTTOM+FRONT, rounding=-2, edges=[BOTTOM+LEFT,BOTTOM+RIGHT])
            attach(TOP)ycyl(d=2, h=snap_l);
}


// ================= Oberteil =================
module top(){
   if(board == "xiao"){
      case(size, part="top");
   } else {
      case(size, part="top", lolinspace=lolinspace, lolinx=lolinx, cutheight=cut);
   }
   // Steg unter der Decke (Decke innen bei z = 0)
   up(0.01)cuboid([x+0.2, rib_w, rib_h], anchor=TOP);
}
