/*
  Case for phyphox light gate
  
  Created by: Heinrich Lauterbach
  License: CC-BY-SA
  This file is licensed under the Creative Commons Attribution-ShareAlike 4.0 International License.
  To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/4.0/
  
  needs BOSL2 library
  download BOSL2 to your libraries folder via:
  
  https://github.com/BelfrySCAD/BOSL2
  
  needs Case2.scad
  https://github.com/HeiLaut/ble-physics-sensors/blob/main/CASE/Case2.scad
*/
include<BOSL2/std.scad>
include<BOSL2/threading.scad>
include<CASE/oled_case.scad>
include<CASE/Case2.scad>

TOPCASE = 1;
BOTTOMCASE = 1;
LEFTPANEL = 1;
RIGHTPANEL = 1;
LOCKSCREW = 1;
STANDSCREW = 1;
NAME = "LS 4872";

led_only=1; //set  to 0 if using the aliexpress break_beam_sensor

RJ45 = false;
USBC = true;
SWITCH = true;


OLED = true;
oled_size = "0.96";

z = 28;
xi = 80;//60
xa = 135;//100
yi = 85;//80
widthbase = 39; //Minimum for lolin lite 32
rod = 1;

widthx = (xa-xi);
widthy = widthbase*2;
ya = yi + widthy/2;
wall = 2;
clearance = 0.2;
cutheight = 4;
d1 = 2;
$fn=50;
lolinspace = 7.4;
dLED = 5.1;


*if($preview)color("tomato")translate([-17.5,-10.5,-9.9])rotate([0,0,90])import("RJ45.stl");
//add parts here

difference(){
    union(){
   if(TOPCASE)translate([0,-z,z/2])rotate([-180,0,0])Top(oled=false,led=true);
   if(BOTTOMCASE)up(z/2)Bottom();
   }//end union
   *down(5)fwd(1)cube(40);
  }
if(LEFTPANEL)translate([(-xa/2-z),0,0])rotate([0,-90,0])leftpanel(button=false,rj45=0,rj45a=RJ45, switch = SWITCH);

if(RIGHTPANEL)translate([xa/2+z,0,0])rotate([0,90,0])rightpanel(jst=0,usb=0, usbC = USBC, switch=0);

if(LOCKSCREW)back(2*z)lockscrew(l=10);
if(STANDSCREW)back(5*z)rotate([0,0,90])standscrew();

//dont modify following code



module rodmount(mount = true,hole=0,l = 30){
      difference(){
      if(!hole)cuboid([15,15,8],rounding=2,except=[TOP,BOTTOM],anchor=BOTTOM);
      if(mount){
         threaded_rod(d=10, pitch = 2, $slop=0.2,internal=true,l = l,orient=TOP,anchor=BOTTOM);
      }
      }//end difference
}//end rodmount



module oled_bezel(){
   module screwshaft(h=4,d1=2,d2=6){
      difference(){
      cylinder(d=d2,h=h);
      cylinder(d=d1,h=h+1);
     }
}
    th = 1.6;//thickness of panel
    difference(){
        down(th/2)cuboid([26.5+2.4,27.5+2.4,th],anchor=BOTTOM);
        //cuboid([33,33,th]);
        back(1)down(th/2)prismoid([24,14],[26,16], chamfer=1, h=th);
    }
    a = 11;
    b = 11;
    h=1.9; //heigth of screwshaft
    down(h+th/2-0.1)for(i=[[a,b,0],[a,-b,0],[-a,b,0],[-a,-b,0]]){
        translate(i)screwshaft(h,2,4);
    }
    //down(th/2+4)rect_tube(isize=[26.5,27.5], wall=1.2, h=4);
    //if(modules)down(4.6)color("green")oled();
}

module buttoncase(cap = true,case =true){
   x = 14;
   y = 17;
   z = 14;
   xi = 12;
   yi = 14.2;
   tol = 0.8;
   if(case)
   difference(){
      cuboid([x,y,z],anchor=TOP);
      up(0.1)cuboid([xi,yi,10],anchor=TOP);
      fwd(1.4)down(6)cuboid([7,y,6],anchor=TOP);
      down(6)cuboid([xi,1.5,6],anchor=TOP);
   }
   // button cap
    if(cap){
      down(0.25)difference(){
         cuboid([xi-tol,yi-tol,4],anchor = BOTTOM);
         down(0.05)cylinder(d=8,h=3.5/2-0.1,anchor = BOTTOM);
         }//end difference
      for(i=[1:90:279]){
         rotate([0,0,i])translate([-4/2-0.75/2,0,0])union(){
            cuboid([0.75,2.7,3.5]);
            translate([-0.75,0,0.25])cuboid([1.5,1,3]);
            translate([0.75/2,2.7/2,-3.5/2+0.7])rotate([90,90,0])linear_extrude(2.7)polygon([[0,0],[0.7,0.5],[0.7,0]]);
         }//end union
      }//end for
      }
  }
module SnapFemale(l =yi, angy = 0,angz = 0,m=0){
   mirror([0,0,m])rotate([0,angy,angz])difference(){
               prismoid(size1=[d1*2,l-clearance*2], size2=[d1*3,l-clearance*2], h=d1,anchor=TOP);
               translate([-1+d1/8,0,d1/4])ycyl(d = d1+clearance*2, h = l-clearance*2);
               cuboid([clearance,l,d1*4/2],anchor = BOTTOM);
               }//end difference
               }//end SnapFemale


module Body(){
    difference(){
        cuboid([xa,ya,z],chamfer = 2, except = [LEFT,RIGHT],anchor=FRONT);
        translate([0,widthy/2,0])cuboid([xi,yi+0.1,z+1],chamfer = 2, except = [TOP,BOTTOM,BACK],anchor=FRONT);
        for(i=[-1,1]){
            translate([i*(xa/2-(widthx/2-wall)/2),wall,0])cuboid([widthx/2-wall+0.01,ya-2*wall,z-2*wall],chamfer = 2, except = [LEFT,RIGHT],anchor=FRONT);
            translate([i*(xa/2-wall),wall/2,0])cuboid([wall,ya-wall,z-wall],chamfer = 2, except = [LEFT,RIGHT],anchor=FRONT);
            }//end for
         translate([0,wall,0])cuboid([xa,widthy/2-2*wall,z-2*wall],chamfer = 2, edges = FRONT,anchor = FRONT);
        
        }//end difference
}//end body        
module Sidepanel(assemble = 0){
   translate(assemble*[(xa/2-wall),wall/2,0])cuboid([wall-clearance*2,ya-wall-clearance*2,z-wall-clearance*2],chamfer = 2, except = [LEFT,RIGHT],anchor=FRONT);

 }

module leftpanel(button=false,rj45=false, switch = false,rj45a=false){
   difference(){
      Sidepanel();
      if(button)translate([-wall/3,15,0])cuboid([wall*2,17,14]);
      if(rj45)translate([0,18.9,0])cuboid([2*wall,20,17]);
      if(rj45a)translate([0,18.3,1])cuboid([2*wall,15,13]);
       if(switch)translate([-0.75,70,0])rotate([90,0,-90])  {   
       switchcase(true);
       down(0.15)left(6)cyl(d=1.5,h=0.4);
       }
   }//end difference
      if(button)translate([-wall/2+0.2,15,0])rotate([0,90,180])buttoncase(false);
      if(rj45){
         translate([-0.8,30.6,0])rotate([90,0,0])import("keystone1.stl");
        
         }
         if(switch)translate([+2.7,70,0])rotate([90,0,-90])switchcase(false);
}//end leftpanel
 
module rightpanel(jst=false,switch=false,usb=false, usbC=false){
   difference(){
      Sidepanel();
      if(switch)translate([-0.75,70,0])rotate([90,0,-90])switchcase(true);
      translate([wall,15.5,-1.8])rotate([0,0,90]){
       if(jst)translate([-7.7,-0.1,-0.4])cuboid([7,3,5.5],rounding=1,except=[FRONT,BACK],anchor=FRONT);
       if(usb)translate([7.3,-0.1,-2.0])cuboid([10.5,3,4.5],rounding=1,except=[FRONT,BACK],anchor=FRONT);
       if(usbC)translate([7.3-2.5,-0.1,-2.0])cuboid([10.5,3,4.5],rounding=1,except=[FRONT,BACK],anchor=FRONT);
       }
      translate([+wall+1,ya/2.5,0])rotate([0,-90,0])rodmount(false);

      }
      translate([+wall/2-0.2,ya/2.5,0])rotate([0,-90,0])rodmount();
      if(switch)translate([-0.74,70,0])rotate([90,0,-90])switchcase(false);

      }
      
module Top(oled=1,led=1){
    difference(){
      union(){
        Body();
        //rod shaft
        if(rod){
         translate([0,12,0])cuboid([16,14,z],chamfer=1,except=[TOP,BOTTOM]);
        }
         }
          if(rod){
         //hole for rod
           translate([0,12,0])cyl(d=11,h=z);
           }
        translate([0,-0.01,cutheight])cuboid([xa+1,ya+1,z],anchor = FRONT+TOP);
        if(OLED){
            translate([-40,20,12])rotate([0,180,90])oledCase(PART = "cutout",oled_size);
        }
        if(OLED){
            translate([-53,50,12])rotate([180,0,0])buttonCase2(PART = "cutout");

        }
        //status LED
        if(led)translate([xa/2-widthx/4,ya-20,0])zcyl(h=xi*3+2,d=dLED);
    }//end difference
    if(led)translate([xa/2-widthx/4,ya-20,z/2-wall+0.1])difference(){
    cuboid([10,10,3],anchor=TOP);
    zcyl(h=xi*3+2,d=dLED);
    }
    for(i=[-1,1]){
      snap_offset = (led_only == 1) ? 0 : 30;
      translate([i*(xi/2+wall-d1/5),ya-(yi-clearance*2)/2-wall-snap_offset/2,cutheight+d1*0.6])ycyl(h=yi-snap_offset,d=d1);
      
      translate([i*(xa/2-(widthx/2-3*wall)/2-wall*1.5-clearance/2),ya-wall+0.01+d1/5,cutheight+d1*0.6])xcyl(h=widthx/2-3*wall,d=d1);

      }//end for
            translate([0,wall-d1/5,cutheight+d1*0.6])xcyl(h=xa-3*wall,d=d1);
            translate([0,widthy/2-wall+d1/5,cutheight+d1*0.6])xcyl(h=xi-3*wall,d=d1);
     if(OLED){
            translate([-40,20,12])rotate([0,180,90])oledCase(PART = "snap",oled_size);
            translate([-40,20,0])rotate([0,180,-90])oledCase(PART = "cover",oled_size);

        }
     if(OLED){
        translate([-53,50,12])rotate([180,0,0])buttonCase2(PART = "snap");
        translate([-53,50,12])rotate([180,0,0])buttonCase2(PART = "cap");
        translate([-53,50,0])rotate([180,0,0])buttonCase2(PART = "cover");


     }

 }
module switchcase(hole = false){
   a = [4.5,4.4,3];//top cut
   b=[5,6,2];
   c= [3.5,4.4,0.5];
   if(hole){
   cuboid([7,3.7,wall*2]);
   }else{
   left(10.7/2)difference(){
      cuboid(b,anchor=RIGHT+BOTTOM);
      cuboid(a,anchor=RIGHT+BOTTOM);
      cuboid(c,anchor=RIGHT+BOTTOM);
      }
    right(10.7/2)mirror([1,0,0])difference(){
      cuboid(b,anchor=RIGHT+BOTTOM);
      cuboid(a,anchor=RIGHT+BOTTOM);
      cuboid(c,anchor=RIGHT+BOTTOM);
      }  
   left(12.5/2+1.25/2+0.4)cyl(d=2.3,h=2,anchor=BOTTOM);
   right(12.5/2+1.25/2+0.4)cyl(d=2.3,h=2,anchor=BOTTOM);
   }
}

module Bottom(){
    module sender_connect(
        hole  = 0,
        d_hole = 8.5,      //6.2
        wall = 6,
        wdt = 10,
        hole_dist = -3+10.5
        ){
    difference(){
        right(3)cuboid([25,12,wall],anchor=BOTTOM, chamfer =-6, edges = [BOTTOM+FRONT]);
        
        translate([18/2-12,0,0])cyl(d = 2.9,h = 8,anchor=BOTTOM);
        down(0.1)right(hole_dist)cyl(d = d_hole, h  = wall*2,anchor= BOTTOM);
    }
    }
    if(led_only == 0)for(i = [-1,1]){
    flip = (i==1) ? 0 : 1;
    mirror([flip,0,0])
    translate([(xi/2+wall),ya-21.5,0])rotate([90,0,90]){
        sender_connect();
        }
        
    }

  difference(){
        union(){
         Body();
         //rod shaft
          if(rod){
         //translate([0,12,0])cuboid([16,16,z],chamfer=1,except=[TOP,BOTTOM]);
         translate([0,0,-5])cuboid([16,widthbase,z/2+4],chamfer=2,except=[LEFT,RIGHT],anchor=FRONT);
         }//end if
         //led mount (IRR and IRE)
         if(led_only == 1){
            for(i=[-1,1]){
            difference(){
               translate([i*(xi/2+2*wall+2),ya-10,-z/2])cuboid([9,8,z/2+cutheight],anchor=BOTTOM+BACK);
               translate([0,ya-10-4,0])xcyl(h=xi*3+2,d=dLED);
               }//end difference
            //translate([i*(xi/2+2*wall),ya-6,-z/2])cuboid([5,8,z/2+cutheight],anchor=BOTTOM+BACK);

         }//end for
         }
         else{
            //translate([1*(xi/2+wall),ya-19,0])rotate([90,0,90])sender_snap();
         }//end else
         }//end union

         //text
         #translate([0,38.9,-8])rotate([90,0,180])text3d(NAME,0.2,7,anchor=CENTER);
          if(rod){
         //hole for rod
           translate([0,12,0])cyl(d=11,h=z);
          // cable hole
           translate([0,28.5,-12])cuboid([20,17,15],chamfer = 6,edges=[TOP+FRONT,TOP+BACK],anchor=BOTTOM)attach(TOP)cuboid([20,5,2],anchor=BOTTOM);

         //screwhole
            translate([0,0,-3])rotate([-90,0,0])rodmount(hole=true,l=12);
            }//end if
        translate([0,-0.01,cutheight])cuboid([xa+1,ya+1,z],anchor = FRONT+BOTTOM);
        
        //hole for LEDs aperture // Blende!
        translate([0,ya-10-4,0])xcyl(h=xi*3+2,d=2);
        //mid markings
        for(i=[-1,1]){
         translate([i*(xi/2+wall/6),ya-10,0])cuboid([wall/3,10,1],anchor=FRONT);
         }//end for
    }//end difference
    
    //female snaps
    side_length = (led_only == 1) ? yi/1.5:yi/1.5-12;
    side_offset = (led_only == 1) ? 0 : 7;
    for(i=[-1,1]){
            translate([i*(-xi/2-wall+0.01),widthy-2*wall-side_offset,d1-d1/4+cutheight-1])SnapFemale(l =side_length,angy=i*90,m=-1+i);
            translate([i*(xa/2-(widthx/2-3*wall)/2-wall*1.5),ya-wall+0.01,d1-d1/4+cutheight-1])SnapFemale(l = widthx/2-3*wall,angy=90,angz = 90);
            }//end for
    translate([0,wall-0.01,d1-d1/4+cutheight-1])SnapFemale(l = xa-3*wall,angy=-90,angz = 90,m=1);
    //translate([0,widthx/2-wall+0.01,d1-d1/4+cutheight-1])SnapFemale(l = xi-3*wall,angy=90,angz = 90);
    translate([0,widthy/2-wall+0.01,d1-d1/4+cutheight-1])SnapFemale(l = xi-3*wall,angy=90,angz = 90);
    
    //lolin mount
    translate([xa/2-28.2-wall+1,16.5,0])rotate([0,0,90])difference(){
        union(){
          translate([0,-23,-z/2])cuboid([26,8,lolinspace],anchor = BOTTOM+FRONT);
          translate([0,24,-z/2])cuboid([26,5.5,lolinspace],anchor = BOTTOM+BACK);
           }//end union
           translate([10.8,-17.6,-z/2])cyl(d=2,h=lolinspace+1,anchor = BOTTOM);
           translate([-10.3,21,-z/2])cyl(d=2,h=lolinspace+1,anchor = BOTTOM);
    }//end difference //end lolin mount
    //RJ45 mount
    if(RJ45)for(i=[0,28])translate([(-xi/2-14.5),5.5+i,-z/2+5-1])difference(){
      cuboid([20,7.5,5]);
      for(k=[-1,1])translate([k*5.5+1.4,0,0.01])cyl(d=2.5,h=5);
    }//end difference //end rj45 mount
 }
 
module standscrew(l=6.5,d = 10, h = 50,cut = true){
   difference(){
      union(){
         threaded_rod(d=d-0.1, pitch = 2, l = l,orient=LEFT,anchor=TOP);
         xcyl(d=10,h=h,anchor=RIGHT);
         }
         if(cut)down(4)cuboid([2*h,10,d],anchor=TOP);
   }
}//end adjscrew

module lockscrew(l=10,d = 10,cut = true){
   difference(){
      union(){
         threaded_rod(d=d-0.1, pitch = 2, l = l,orient=LEFT,anchor=TOP,bevel1=true);
         cuboid([d*1.5,d*2.5,d],chamfer = 2, except=[RIGHT],anchor = RIGHT);
         }
      if(cut)down(4)cuboid([80,80,d],anchor=TOP);
}
}



