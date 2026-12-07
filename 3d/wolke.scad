// =====================================================================
//  Wand-Wolke – 4 × 8x8 WS2812B (32x8), Halo, PIR, Lichtsensor
//  Koordinaten: x = Modulrichtung a (lang), y = b (hoch), z = Tiefe ab Sichtseite
//  Teil über "teil" wählen (oder Fenster → Customizer), F6, STL exportieren.
//  Alle Teile liegen bereits in Druckorientierung.
// =====================================================================

/* [Auswahl] */
teil = "vorschau";  // [vorschau, front, sockel, gitter, klemme, front_links, front_rechts, sockel_links, sockel_rechts, lasche]
explosion = 0;      // [0:5:60] Teile in der Vorschau auseinanderziehen
geteilt = false;    // true nur für Druckbetten unter 400 mm: Front/Sockel in Hälften + Laschen

/* [Modul – gemessen] */
modul_a    = 66.7;
modul_b    = 65.7;
bestueck_a = 61.8;
bestueck_b = 64.6;
led        = 5.0;
modul_dick = 3.3;
n_mod      = 4;
spiel_a    = 0.65;     // Luft der Modultasche in a (alle 4 Module zusammen)
spiel_b    = 0.65;     // Luft der Modultasche in b

/* [Gitter] */
gitter_tiefe = 8.0;
gitter_wand  = 1.2;
gitter_rand  = 1.2;    // Außenwand in b
gitter_spiel = 0.4;

/* [Front] */
front_dick   = 2.0;    // Wolkenfront außerhalb des Displays
fenster_dick = 0.8;    // Front über dem Display
wand         = 2.0;    // Seitenwand der Wolke
front_tiefe  = 18.0;   // Tiefe der Frontschale
display_y    = -8;     // Lage des Displays in der Wolke
rahmen_wand  = 3.0;    // Wand des Displayrahmens
press        = 0.2;    // Vorspannung der Klemmen auf die Module

/* [Sensoren] */
pir_pos  = [-60, -66];   // von vorne gesehen rechts unten
pir_d    = 10.4;       // Linse AM312 (bitte nachmessen)
ldr_pos  = [ 60, -66];   // von vorne gesehen links unten
ldr_d    = 6.0;        // Sackloch von innen, vorne bleiben 0,8 mm stehen (Licht scheint durch)

/* [ESP32-Halter] */
esp_pos = [0, 58];     // über dem Display, mittig
esp_l   = 56;          // Platinenlänge (DevKit 30/38 Pin ≈ 52–55 mm)
esp_b   = 29;          // Platinenbreite
esp_h   = 10;          // Abstand Front ↔ Platinenunterseite (Platz für Stiftleisten)

/* [Sockel / Halo] */
ueberstand   = 14;     // Front steht so weit über den Sockel → Halo
sockel_wand  = 2.4;
sockel_hoehe = 20;     // inkl. Flansch; Abstand Front ↔ Wand ≈ sockel_hoehe - 2,4
flansch_dick = 2.4;
nut_breite   = 12.5;   // LED-Streifen 10 mm (+ Silikon)
nut_tiefe    = 1.0;
nut_z        = 5.0;    // Unterkante der Nut ab Flansch
schluesselloch_pos = [[-95, 42], [95, 42]];
kabel_x      = 40;     // Kabelausgang unten

/* [Wolkenform] */
// Grundkörper: Hülle zweier Kreise, darauf Wölbungen [x, y, r]
basis  = [[-145, -48, 37], [145, -48, 37]];
beulen = [[-150, -40, 45], [-92, 14, 64], [5, 22, 82], [100, 8, 66], [150, -42, 43]];
rundung = 10;          // Radius der Kehlen zwischen den Wölbungen

$fn = 96;

// ---------- abgeleitete Maße ----------
pa = (bestueck_a - led) / 7;
pb = (bestueck_b - led) / 7;
disp_a  = n_mod * modul_a + spiel_a;                 // Tasche in a (Gitter + Module)
grid_a  = modul_a - 0.15;                            // ein Gitterteil
grid_b  = 8*pb - gitter_wand + 2*gitter_rand;
tasche_gb = grid_b + gitter_spiel;                   // Gittertasche b
tasche_mb = modul_b + spiel_b;                       // Modultasche b
z_grid  = fenster_dick;
z_mod   = z_grid + gitter_tiefe;
z_top   = z_mod + modul_dick - press;                // Oberkante Rahmen = Unterseite Klemme
rahmen_ay = tasche_gb/2 + rahmen_wand;               // halbe Außenhöhe Rahmen
dom_y   = rahmen_ay + 1.5;                           // Schraubdome
grenzen = [for (k = [0:n_mod]) (k - n_mod/2) * modul_a];
mitten  = [for (k = [0:n_mod-1]) (k - (n_mod-1)/2) * modul_a];
kerbe   = 15;          // Aussparung für Lötpads je Seite einer Modulgrenze
lasche_pos = [[0, display_y + 52], [0, display_y - 52]];

module cbox(x, y, z) translate([-x/2, -y/2, 0]) cube([x, y, z]);

// ---------- Wolkenkontur ----------
module wolke_roh() {
    union() {
        hull() for (c = basis) translate([c[0], c[1]]) circle(r = c[2]);
        for (c = beulen) translate([c[0], c[1]]) circle(r = c[2]);
    }
}
module wolke(o = 0) {   // o < 0 = nach innen versetzt
    offset(r = o) offset(r = -rundung) offset(delta = rundung) wolke_roh();
}
module ring2d(o1, o2) difference() { wolke(o1); wolke(o2); }

// ---------- Frontschale ----------
module rahmen2d() {
    union() {
        square([disp_a + 2*rahmen_wand, 2*rahmen_ay], center = true);
        for (x = mitten, s = [-1, 1]) translate([x, s*dom_y]) circle(r = 4);
    }
}

module front_ganz() {
    difference() {
        union() {
            linear_extrude(front_dick) wolke();
            linear_extrude(front_tiefe) ring2d(0, -wand);
            // Anschlag für den Sockelflansch (gestuft, druckbar ohne Stützen)
            z_an = front_tiefe - flansch_dick;
            for (i = [0:2]) translate([0, 0, z_an - 1.5 + i*0.5])
                linear_extrude(0.5) ring2d(-wand + 0.1, -wand - 0.5*(i+1));
            // Displayrahmen mit Schraubdomen
            translate([0, display_y, 0]) linear_extrude(z_top) rahmen2d();
            // Sensorröhrchen
            translate([pir_pos[0], pir_pos[1], 0]) cylinder(d = pir_d + 3.2, h = 12);
            translate([ldr_pos[0], ldr_pos[1], 0]) cylinder(d = ldr_d + 3.2, h = 10);
            // Dome für die Verbindungslaschen (nur geteilt)
            if (geteilt) for (p = lasche_pos, s = [-1, 1]) translate([s*20, p[1], 0]) cylinder(r = 3.5, h = front_dick + 4);
            translate([esp_pos[0], esp_pos[1], 0]) esp_halter();
        }
        translate([0, display_y, 0]) {
            // Gittertasche inkl. dünnem Fenster, darüber Modultasche
            translate([0, 0, z_grid]) cbox(disp_a, tasche_gb, gitter_tiefe + 0.01);
            translate([0, 0, z_mod])  cbox(disp_a, tasche_mb, z_top - z_mod + 1);
            // Kabel-/Lötpad-Kerben an den Modulgrenzen (nur im Displayrahmen)
            kerb_h = rahmen_ay - tasche_mb/2 + 0.5;
            for (x = grenzen, s = [-1, 1])
                translate([x, s*(tasche_mb/2 + kerb_h/2 - 0.01), z_mod]) cbox(2*kerbe, kerb_h, z_top - z_mod + 1);
            // Löcher in den Schraubdomen
            for (x = mitten, s = [-1, 1]) translate([x, s*dom_y, z_top - 8]) cylinder(d = 2.6, h = 9, $fn = 24);
        }
        translate([pir_pos[0], pir_pos[1], -1]) cylinder(d = pir_d, h = 20);
        translate([ldr_pos[0], ldr_pos[1], fenster_dick]) cylinder(d = ldr_d, h = 20);
        if (geteilt) for (p = lasche_pos, s = [-1, 1]) translate([s*20, p[1], front_dick - 0.5]) cylinder(d = 2.6, h = 10, $fn = 24);
        // Kabelbinder-Tunnel unter der Platine
        translate([esp_pos[0], esp_pos[1], 0]) for (s = [-1, 1])
            translate([s*(esp_l/2 - 3), 0, front_dick + 2]) cbox(4, 40, 2.5);
    }
}

// ESP32: zwei Auflageböcke an den kurzen Enden (zwischen den Stiftleisten),
// Anschlag an der Antennenseite, USB-Seite offen. Befestigung mit Kabelbinder.
module esp_halter() {
    for (s = [-1, 1]) translate([s*(esp_l/2 - 3), 0, 0]) cbox(6, 14, front_dick + esp_h);
    translate([esp_l/2 + 1.25, 0, 0]) cbox(2.5, 14, front_dick + esp_h + 3);
}

// ---------- Sockel (Flansch auf dem Druckbett) ----------
module sockel_ganz() {
    difference() {
        union() {
            linear_extrude(flansch_dick) ring2d(-wand - 0.2, -ueberstand - sockel_wand);
            linear_extrude(sockel_hoehe) ring2d(-ueberstand, -ueberstand - sockel_wand);
            // Säulen für die Schlüssellöcher
            for (p = schluesselloch_pos) linear_extrude(sockel_hoehe) intersection() {
                wolke(-ueberstand);
                translate([p[0], p[1] + 15]) square([18, 50], center = true);
            }
        }
        // Nut für den Halo-LED-Streifen
        translate([0, 0, nut_z]) linear_extrude(nut_breite) ring2d(-ueberstand + 1, -ueberstand - nut_tiefe);
        // Schlüssellöcher: Kopf-Ø 9, Schaft 4,5, Kopfkanal hinter 3 mm Steg
        for (p = schluesselloch_pos) translate([p[0], p[1], 0]) {
            translate([0, 0, -1]) cylinder(d = 9.5, h = sockel_hoehe + 2);
            translate([0, 0, sockel_hoehe - 8]) hull() { cylinder(d = 9.5, h = 5); translate([0, 9, 0]) cylinder(d = 9.5, h = 5); }
            translate([0, 0, sockel_hoehe - 4]) hull() { cylinder(d = 4.5, h = 5); translate([0, 9, 0]) cylinder(d = 4.5, h = 5); }
        }
        // Kabelausgang unten (wandseitig) + Durchführung für den Streifen
        translate([kabel_x, -150, sockel_hoehe - 7]) cbox(10, 200, 10);
        translate([kabel_x - 15, -150, nut_z + nut_breite/2]) rotate([90, 0, 0]) cylinder(d = 5, h = 200, center = true, $fn = 24);
    }
}

// ---------- Kleinteile ----------
module gitter() {
    oa = pa - gitter_wand;  ob = pb - gitter_wand;
    linear_extrude(gitter_tiefe) difference() {
        square([grid_a, grid_b], center = true);
        for (i = [0:7], j = [0:7]) translate([(i - 3.5)*pa, (j - 3.5)*pb]) square([oa, ob], center = true);
    }
}

module klemme() {   // H-Form, eine pro Modul, Schrauben in die Dome
    lip = 3;
    breite = modul_a - 2*kerbe;
    difference() {
        linear_extrude(3) union() {
            for (s = [-1, 1]) translate([0, s*(tasche_mb/2 - lip + (dom_y + 4.5 - tasche_mb/2 + lip)/2)])
                square([breite, dom_y + 4.5 - tasche_mb/2 + lip], center = true);
            square([10, 2*dom_y], center = true);
        }
        for (s = [-1, 1]) translate([0, s*dom_y, -1]) cylinder(d = 3.4, h = 5, $fn = 24);
    }
}

module lasche() {
    difference() {
        hull() for (s = [-1, 1]) translate([s*26, 0, 0]) cylinder(r = 6, h = 3);
        for (s = [-1, 1]) translate([s*20, 0, -1]) cylinder(d = 3.4, h = 5, $fn = 24);
    }
}

module haelfte(seite) intersection() {
    children();
    translate([seite < 0 ? -500 : 0, -500, -10]) cube([500, 1000, 200]);
}

// ---------- Ausgabe ----------
if (teil == "front")         front_ganz();
if (teil == "sockel")        sockel_ganz();
// "links"/"rechts" = von vorne gesehen (Sichtseite liegt bei z = 0, daher ist +x vorne links)
if (teil == "front_links")   haelfte(1)  front_ganz();
if (teil == "front_rechts")  haelfte(-1) front_ganz();
if (teil == "sockel_links")  haelfte(1)  sockel_ganz();
if (teil == "sockel_rechts") haelfte(-1) sockel_ganz();
if (teil == "gitter") gitter();
if (teil == "klemme") klemme();
if (teil == "lasche") lasche();
if (teil == "vorschau") {
    color("white", 0.9) front_ganz();
    translate([0, 0, front_tiefe - flansch_dick + 3*explosion]) color("lightgray") sockel_ganz();
    for (x = mitten) translate([x, display_y, z_grid + explosion]) color("dimgray") gitter();
    for (x = mitten) translate([x, display_y, z_top + 2*explosion]) color("orange") klemme();
    // ESP32-Platine (nur zur Anschauung)
    translate([esp_pos[0], esp_pos[1], front_dick + esp_h + 2*explosion]) color("seagreen") cbox(esp_l - 2, esp_b, 1.6);
}
