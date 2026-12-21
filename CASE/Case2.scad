/*
  Universal Electronic Case
  
  Version: 0.41 //July 2026
  
  Created by: Heinrich Lauterbach
  License: CC-BY-SA
  This file is licensed under the Creative Commons Attribution-ShareAlike 4.0 International License.
  To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/4.0/
  
  needs BOSL2 library
  download BOSL2 to your libraries folder via: https://github.com/BelfrySCAD/BOSL2
*/





include<BOSL2/std.scad>
include<BOSL2/threading.scad>



$fn = 50;
test();
module test(){
lolinspace = 5;
z = 30;
x=80;
y=70;
*case([x,y,z],part="bottom",explode = 25,rd=2,lolinspace = lolinspace,reset = 0, thread = 0,clearance = 0.2,button  = 0,embosstext = "TEST");
*case([x,y,z],part="top",explode = 50,rd=2,lolinspace = lolinspace,button = 1,reset = 0, thread = true,usbC = 1, wall=2,jst = 1,switch=1,charge_view = 1,
   power_view = 1);
*color("red")translate([-11.5,16.5,lolinspace-12])rotate([180,0,-90])import("lolin32_lite.stl");
}
////must be larger than 1.5 mm
module case(
   size = [15,15,15], //size [x,y,z]
   clearance = 0.15, //overall clearance,
   plate_clearance = 0,//makes the plate smaller, if the print of the large parts gets a bit loose, while printing
   wall = 2, //wall thickness
   rd = 2, //chamfer radius
   cutheight = 2, //offset of cutheight
   snap = 2, //width of snap 
   part = "all",//top, bottom, plate, switchclip (Bügel für den Ein/Aus-Schalter)
   explode = 0, //show parts seperate
   lolin32lite = true, //lolin32lite mount
   lolinspace = 7.4, //spacing of lolin32lite aboce bottom part
   lolinsnap = 0,
   thread = false, //add thread on bottom part for rod
   button = false,//add buttonhole on top part
   reset = false, //add reset button
   usb = false, //add cutout for micro usb on plate
   usbC = false,//add cutout for usb-c on plate
   jst = false,//add cutout for jst (battery)
   lolinx = 0,//x-offset of lolin32lite
   charge_view = 0,//add hole on top to see charging-LED
   power_view = 0,//add hole on top to see power-LED
   buttonpos = [0,4],//position of button in top part [x,y]
   switch = 0, //mounting for on-off-switch in plate (Bügel separat: part = "switchclip")
   switchpos = [0,5],//switch postion [y,z]
   switchrot = 0,//rotation of switch in degree
   embosstext = "",//embosstext on bottom part
   embossrot = [90,0,90],
   embossheight = 0.4,//embossheight means depth
   embosspos = [0,-5]
   )
   {
   x = size[0];
   y = size[1];
   z = size[2];
   embosspos = [x/2+wall-0.2,embosspos[0],embosspos[1]];


   ox = x+2*wall;
   oy = y+4*wall;
   oz = z+2*wall;
   // select chamfer OR rounding
   //chamfer = 1;
   //rounding = 1;

   //rd = 2;

   clearance = clearance;

   //overlap of front and back plate into body
   overlap = 1;

   //height of cut between upper and lower half. 0 means in the middle <1 upper half bigger than lower half; >1 lower half bigger than upper half
   //cutheight = snap;

   //snap parts
   d1 = snap;

   if(cutheight>z/2-wall){
      echo("Cuthehgt to large");
   }
   module body(explode = 2,part){
         module both(){
            difference(){
            cuboid([ox,oy,oz],chamfer = rd,except=[FRONT,BACK]);
            cuboid([x,oy+1,z],chamfer = rd,except=[FRONT,BACK]);
            for(i = [-1,1]){
               translate([0,i*(-y/2-wall/2),0])cuboid([x+2*overlap+clearance*2,wall+clearance*2,z+2*overlap+clearance*2],chamfer = rd,except=[FRONT,BACK]);
               }//end for
            }//end difference
            }//end both
            
          //top part of the case
         module upper(){
            difference(){
               both();
               translate([0,0,cutheight])cuboid(x*y,anchor=TOP);
               if(button){
                  translate([buttonpos[0],buttonpos[1],z/2])rotate([180,0,90])buttonCase2("cutout",wall);
                  }
               //reset button
               if(reset){
                  translate([-0.8,-y/2+5,z/2+0.1])difference(){
                     union(){
                        cyl(d=10,h=4);
                        cuboid([10,10,4],anchor=FRONT);
                        }//end union
                       cyl(d=8.5,h=4);
                       cuboid([8.5,10,4],anchor=FRONT);
                     }//end difference
                     translate([-0.8,-y/2+5,z/2-1])union(){
                        cyl(d=10,h=4);
                        cuboid([10,10,4],anchor=FRONT);
                  }//end union
                  //LED-cutouts
                

                  }//end if reset
                  if(charge_view)translate([-5.75+lolinx,-6.8-y/2+52/2,z/2])cyl(d=1.5,h=10);
                  if(power_view)translate([7.15+lolinx,15.4-y/2+52/2,z/2])cyl(d=1.5,h=10);
            }//end difference
            
            //snap connector male
            for(i = [-1,1]){
               translate([i*(-x/2-d1/4),0,cutheight+d1/2])difference(){
                  ycyl(d = d1, h = y-clearance*2);
                  translate([-i*d1/4,0,0])cuboid([3*d1/4,y-clearance*2,d1]);
                  }
               }//end for
            if(button){
               translate([buttonpos[0],buttonpos[1],z/2])rotate([180,0,90]){
               buttonCase2("snap");
               up(10)buttonCase2("cover");
               down(5)buttonCase2("cap");

               }
               }
            if(reset){
                translate([-0.8,-y/2+3.5,z/2+1])cyl(d=3,h=z-lolinspace-2.6,anchor=TOP);

            }
         }//end uppercase
         
         //lower part of the case
         module lower(){
            difference(){
               both();
               translate([0,0,cutheight])cuboid(x*y,anchor=BOTTOM);
               if(button){
                  translate([buttonpos[0],buttonpos[1],-z/2])rotate([0,0,90])buttonCase2("cutout",wall);
                  }
               if(thread){
                  translate([0,0,-z/2])cuboid([13,13,15],rounding=2,except=[TOP,BOTTOM]);
               }//end if thread
               //embosstext
               if(embosstext!="")translate(embosspos)rotate(embossrot)text3d(embosstext,size=6,h=embossheight,anchor=CENTER);
            }//end difference
            //snap connector female
            for(i=[-1,1]){
               difference(){
                  translate([i*(x/2),0,cutheight+d1/8])rotate([0,i*90,0])prismoid(size1=[d1*2,y-clearance*2], size2=[d1*3,y-clearance*2], h=d1,anchor=TOP);
                  translate([i*(x/2+d1/4),0,cutheight+d1/2])ycyl(d = d1+clearance*2, h = y-clearance*2);
                  translate([i*(x/2-clearance/2),0,cutheight])cuboid([clearance,y,d1*4/2],anchor = BOTTOM);
                  }//end difference
               }//end for
               if(button){
               translate([buttonpos[0],buttonpos[1],-z/2])rotate([0,0,90]){
                buttonCase2("snap");
                up(10)buttonCase2("cover");
                down(5)buttonCase2("cap");

               }
               }
              if(lolin32lite){
                  translate([lolinx,-(y-52)/2,0])difference(){
                     union(){
                        translate([0,-23,-z/2])cuboid([25,7.3,lolinspace],anchor = BOTTOM+FRONT);
                        translate([0,24,-z/2])cuboid([26,5.5,lolinspace],anchor = BOTTOM+BACK);
                        if(lolinsnap){
                            for(i=[-1,1])translate([i*13.3,-24.5,-z/2])cuboid([1.2,8,lolinspace+1.7],anchor =BOTTOM+FRONT,rounding = -2, edges = [BOTTOM+LEFT,BOTTOM+RIGHT])
                                attach(TOP)ycyl(d=2,h=8 );
                        }//end if lolinsnap
                     }//end union
                  translate([10.8,-17.6,-z/2])cyl(d=2,h=lolinspace+1,anchor = BOTTOM);
                  translate([-10.3,21,-z/2])cyl(d=2,h=lolinspace+1,anchor = BOTTOM);
                 }//end difference
               }//end if lolin32lite
               
               //threadmount
               if(thread){
                  translate([0,0,-z/2-wall])rodmount();
               }//end if thread
         }//end lowercase
         if(part == "upper"){
            up(explode/2)upper();
            }else{
            down(explode/2)lower();
            }
         
         
   }//end body
   module frontplate(plate_clearance=plate_clearance){
      cuboid([x+2*overlap-plate_clearance,wall,z+2*overlap-plate_clearance],chamfer = rd,except=[FRONT,BACK]);
      }//end frontplate



   if(part == "all"){
      body(explode,"upper");
      body(explode,"lower");
      fwd(explode+y/2+wall/2)frontplate();
      back(explode)translate([0,-1*(-y/2-wall/2),0])frontplate();
      }
   if(part == "top"){
      down(z/2)body(explode,"upper");

   }
   if(part == "bottom"){
      up(z/2)body(explode,"lower");

   }
   if(part == "plate"){
      back(wall/2)fwd(explode)up(z/2-12){
      difference(){
         frontplate();
         if(usb)translate([7.2+lolinx,0,-z/2+2.3+lolinspace])cuboid([7.5,5,3.8],rounding = 1, except=[FRONT,BACK]);
         if(usbC)translate([6.4+lolinx,0,-z/2+2.5+lolinspace])cuboid([11,5,4],rounding = 1, except=[FRONT,BACK]);
         if(jst)translate([-8.5+lolinx,0,-z/2+3.7
+lolinspace])cuboid([9,5,6],rounding = 1, except=[FRONT,BACK]);
         //of/on switch hole
         if(switch)translate([switchpos[0],0,switchpos[1]])rotate([-90,switchrot,0]){
           switchcase("hole");
           translate([6,0,-wall/2+0.2])cyl(d=2,h=0.4);
           }
         }
         //of/on switch mount
         if(switch)translate([switchpos[0],wall/2-0.01,switchpos[1]])rotate([-90,switchrot,0])switchcase("mount");
   }
   }
   if(part == "switchclip"){
      switchcase("print");
   }
}//end case

// Ein/Aus-Schiebeschalter (SS12D00) mit Aufclip-Bügel
// part: "hole"  = Durchbruch im Plate (abziehen)
//       "mount" = Halterung auf der Plate-Innenseite (z=0 = Innenfläche)
//       "clip"  = Bügel in Einbaulage
//       "print" = Bügel druckfertig auf der Seite (Schlitz oben, ohne Support)
module switchcase(part = "mount"){
   // Schalter
   flange    = [19.5, 4.4, 0.5]; // Flansch [Länge, Breite, Dicke]
   body_l    = 10.5;             // Körperlänge
   body_h    = 5;                // Körpertiefe hinter dem Flansch
   hole_dist = 14.55;            // Abstand der Flanschlöcher
   sw_hole   = [7, 3.7];         // Durchbruch Schiebeknopf
   // Passungen
   pin_d     = 2.1;              // Positionierstift (Loch 2.8)
   fit_l     = 0.3;              // Spiel Rahmen <-> Flansch in Länge (je Seite)
   fit_w     = 0.25;             // Spiel Rahmen <-> Flansch in Breite (je Seite)
   tol       = 0.1;              // Spiel Bügel <-> Block
   preload   = 0.2;              // Vorspannung der Brücke auf den Schalterkörper
   // Rastung (45°-Hinterschneidung, druckbar ohne Support)
   dove      = 1.2;              // Hakenüberdeckung
   dove_z    = 1.2;              // Beginn der Hinterschneidung über Plate
   dove_gap  = 0.15;             // Spiel Haken <-> Schräge
   top_ch    = 0.4;              // Einführfase oben außen am Block
   // Bügel
   clip_w    = 8;                // Breite
   frame_w   = 10.4;             // Breite der Blöcke
   leg_t     = 2;                // Beindicke
   leg_gap   = 0.3;              // Abstand Beinende <-> Plate
   bridge_t  = 2.5;              // Brückendicke
   slot      = [7.5, 3.5];       // Kabelschlitz, zu einer Seite offen
   // abgeleitet
   frame_in  = body_l/2 + fit_l;
   pocket    = flange[0]/2 + fit_l;
   block_out = pocket + 1 + dove;
   dove_in   = block_out - dove;
   frame_h   = dove_z + dove + 0.8;
   leg_in    = block_out + tol;
   leg_out   = leg_in + leg_t;
   tip       = dove_in + tol;                      // Hakenspitze
   hz        = dove_z + tol - dove_gap*sqrt(2);    // Oberkante Hakenspitze
   tipb      = hz - 0.15;                          // Unterkante Hakenspitze
   bridge_z  = flange[2] + body_h - preload;
   top_z     = bridge_z + bridge_t;

   if(part == "hole") cuboid([sw_hole[0], sw_hole[1], 6]);
   if(part == "mount") xflip_copy(){
      difference(){
         // Block mit Einführfase oben außen
         right(frame_in) cuboid([block_out - frame_in, frame_w, frame_h], anchor = LEFT+BOTTOM, chamfer = top_ch, edges = TOP+RIGHT);
         // Tasche für das Flanschende
         translate([pocket, 0, -1]) cuboid([pocket - frame_in + 1, flange[1] + 2*fit_w, frame_h + 2], anchor = RIGHT+BOTTOM);
         // 45°-Hinterschneidung (Fase bleibt als Überhang stehen), an beiden Enden geschlossen
         translate([dove_in, 0, -1]) cuboid([dove + 1, clip_w + 2*tol, dove_z + dove + 1], anchor = LEFT+BOTTOM, chamfer = dove, edges = TOP+LEFT);
      }
      right(hole_dist/2) cyl(d = pin_d, h = 2, anchor = BOTTOM, chamfer2 = 0.3);   // Positionierstift
   }
   if(part == "clip") clip();
   if(part == "print") up(clip_w/2) xrot(90) clip();

   module clip(){
      difference(){
         up(leg_gap) cuboid([2*leg_out, clip_w, top_z - leg_gap], anchor = BOTTOM);
         // Innenraum: Fasen oben = Verstärkung, Fasen unten = 45°-Oberseite der Haken
         up(hz) cuboid([2*leg_in, clip_w + 2, bridge_z - hz], anchor = BOTTOM, chamfer = dove, except = [FRONT, BACK]);
         // unter den Haken: Fasen = Einführschräge
         up(tipb) cuboid([2*leg_in, clip_w + 2, tipb + 1], anchor = TOP, chamfer = dove, edges = [TOP+LEFT, TOP+RIGHT]);
         // Durchgang zwischen den Hakenspitzen
         up(bridge_z) cuboid([2*tip, clip_w + 2, bridge_z + 1], anchor = TOP);
         // Kabelschlitz, zu einer Seite offen
         translate([0, -slot[1]/2, bridge_z]) cuboid([slot[0], clip_w, 2*bridge_t + 2], anchor = FRONT);
      }
   }
}//end switchcase


module rodmount(){
      difference(){
      translate([0,0,0])cuboid([15,15,8],rounding=2,except=[TOP,BOTTOM],anchor=BOTTOM);
      threaded_rod(d=10, pitch = 2, $slop=0.2,internal=true,l = 8,orient=TOP,anchor=BOTTOM);
      }//end difference
}//end rodmount



module standscrew(l=10,d = 10, h = 50){
   difference(){
      union(){
         threaded_rod(d=d-0.1, pitch = 2, l = l,orient=LEFT,anchor=TOP);
         xcyl(d=10,h=h,anchor=RIGHT);
      }//end union
      translate([-(h+l)/2+l,0,-d+1.5])cuboid([h+l,d,d]);
      }
}//end standscrew

module buttonCase2(PART = "cutout",w=2){
    if(PART == "cutout")cutout();
    if(PART == "snap")snap();
    if(PART == "cover")cover();
    if(PART == "cap")cap();
    $fn = 60;
    wall = w;
    PARTS = 0;
    CUT = 0;
    FACE = FRONT;
    tol = 0.2;
    //OLED BOARD
    boardSize = [12.2,12.5,7];
    //OLED DISPLAY
    disSize = [8,8];

    


    module cutout(){
        union(){
           cuboid([disSize[0],disSize[1],wall+1],rounding = 1, except=[TOP,BOTTOM],anchor=TOP);
            
            }
            }
    
    
    module snap(){       
        difference(){
            for(i=[-1,1]){
            fwd(i*(boardSize[1]/2+1+tol)){
                cuboid([boardSize[0],2,boardSize[2]],anchor=BOTTOM);
                translate([0,-i/2,boardSize[2]-1])xcyl(d = 2,h = boardSize[0]);
                }
             
                translate([-(boardSize[0]/2-wall/2)*i,0,0])color("blue")cuboid([wall,boardSize[1],3.2],anchor=BOTTOM);
                
            
            }
            for(k=[-1,1])for(i=[-1,1])translate([i*(boardSize[0]/2-2),k*4.1,3.2])cyl(d=1.5,h=0.75,anchor=TOP);
            }
    }

    module cover(){
        difference(){
            cuboid([boardSize[0]+2*wall+tol*2,boardSize[1]+2*wall+4,boardSize[2]+tol*2+wall],anchor=BOTTOM,chamfer=1,edges=TOP);
            cuboid([boardSize[0]+tol*3,boardSize[1]+2*wall+3*tol,boardSize[2]+tol*2],anchor=BOTTOM);
            for(i=[-1,1]){
                translate([0,-i*(boardSize[1]/2+1+tol+1/2),boardSize[2]-1-tol/2])xcyl(d = 2+tol,h = boardSize[0]);
                translate([0,4.5*i,boardSize[2]])cyl(d=2,h=1.5,anchor=BOTTOM);
                translate([6.8*i,0,boardSize[2]-1.5])cuboid([3,10,6],anchor=BOTTOM);
              }
                
    }
    }
    
    module cap(){
    cuboid([disSize[0]-0.5,disSize[1]-0.5,wall],rounding = 1, except=[TOP,BOTTOM],anchor=TOP);

    rotate([180,0,0])for(i=[1:90:279]){
         rotate([0,0,i])translate([-2.5,0,0])union(){
            cuboid([0.75,2.7,1.75],chamfer = -0.75,anchor=TOP, edges = [TOP+LEFT],);
            *translate([-0.5,0,0.25])cuboid([1.2,1,3]);
            translate([0.75/2,2.7/2,-3.5/2+0.7])rotate([90,90,0])linear_extrude(2.7)polygon([[0,0],[0.7,0.3],[0.7,0]]);
         }//end union
      }//end for
      }

}

module buttoncase(cap = true){
   x = 14;
   y = 17;
   z = 14;
   xi = 12;
   yi = 14.2;
   tol = 0.8;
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
            translate([0.75/2,2.7/2,-3.5/2+0.7])rotate([90,90,0])       linear_extrude(2.7)polygon([[0,0],[0.7,0.5],[0.7,0]]);
         }//end union
      }//end for
      }
     
}
