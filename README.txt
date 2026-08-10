RAF - Racunarska grafika 2025/2026
Projekat - Interaktivna 3D simulacija Solarnog sistema

Autori:
- Anja Aprcović 70/24 SI
- Luka Stoiljkovic 116/24 SI

Podela rada:
- Anja: osnovna arhitektura solarnog sistema (proceduralna sfera, hijerarhija
  Sunce-Zemlja-Mjesec-Jupiter, planet/sun sejderi), inicijalna implementacija
  god-rays efekta, proceduralno zvjezdano nebo (starfield_shader), doterivanje
  osvjetljenja na planetama (Fresnel rub-osvjetljenje, mesanje night-lights
  teksture), dokumentacija
- Luka: fleksibilan post-processing pipeline i bloom efekat, ispravke na
  god-rays/bloom (tip uniformi, postepeno gasenje efekta), pojas asteroida
  (proceduralna dinamicka geometrija)

1. Opis projekta

Interaktivna 3D aplikacija koja prikazuje pojednostavljeni model Solarnog
sistema: Sunce, Zemlju sa Mjesecom i Jupiter, sa proceduralno generisanom
geometrijom i teksturama, dinamickim pojasom asteroida, proceduralnim
zvjezdanim nebom i post-processing efektima (bloom i god rays). Razvijeno
u C-u, OpenGL 3.3 / GLSL 330, uz koriscenje RAFGL biblioteke sa vjezbi
(nemodifikovana).

2. Kontrole
W / A / S / D      - kretanje kamere napred / nazad / lijevo / desno
Lijevi klik + mis     - rotacija pogleda (kursor se sakriva dok je LMB drzan)
Shift               - ubrzano kretanje
Space / Ctrl        - kretanje gore / dole
Esc                 - izlaz iz aplikacije


3. Ispunjen minimum od 3 specificne teme (sa liste iz zadatka)

1) Procedural texture generation - sve albedo teksture (Zemlja, Mjesec,
   Jupiter, Sunce) i emisivna night-lights tekstura su proceduralno
   generisane na CPU-u (multi-oktavni value-noise sa kosinusnom
   interpolacijom, proc_textures.h), nista nije ucitano sa diska
2) Volumetric light scattering - god-rays post-process efekat (radijalni
   uzorci ka projektovanoj poziciji Sunca na ekranu, sa exposure/decay/
   density/weight parametrima), pp_godrays sejder
3) Animated particle systems / emitter systems - pojas asteroida (400
   cestica), pozicije i velicine se svaki frejm racunaju na CPU-u po
   cestici i strimuju na GPU (glBufferSubData), renderuju se kao
   nezavisni point-sprite-ovi sa proceduralnom varijacijom boje


4. Detaljan pregled primenjenih graficke tehnika

a) Novi/modifikovani sejderi (u odnosu na primere sa vjezbi)
   - planet_shader: Lambert osvjetljenje + Fresnel rub-osvjetljenje
     ("atmosfera") + mesanje nocne/emisivne teksture na tamnoj strani planete
   - sun_shader: emisivni sejder sa animiranim "treperenjem" povrsine
     (pomjeranje UV uzorkovanja kroz vreme, sinusno/kosinusno)
   - starfield_shader: proceduralno zvjezdano nebo bez ijedne teksture ili
     modela - pravac pogleda se rekonstruise iz inverzne view matrice i FOV-a,
     a zvijezde se generisu grid-based hash tehnikom, sa variranjem sjaja i boje
   - asteroid_shader: point-sprite sejder (GL_POINTS + gl_PointSize), krug
     umjesto kvadrata (discard u fragment sejderu) i proceduralna boja po
     asteroidu na osnovu hash-a od pozicije
   - post-processing sejderi: pp_threshold (izdvajanje svijetlih piksela),
     pp_blur_h / pp_blur_v (5-tap separabilni Gausov blur za bloom),
     pp_godrays (radijalni blur ka projektovanoj poziciji Sunca na ekranu,
     sa fade-om kad je Sunce van kadra), pp_composite (sabiranje scene +
     bloom + god rays, Reinhard tone mapping)

b) Proceduralna i/ili dinamicka geometrija
   - Sfere svih nebeskih tijela generisu se proceduralno (UV sfera,
     sphere_gen.h) - nisu ucitane iz OBJ fajla
   - Pojas asteroida (400 cestica) se svaki frejm azurira na CPU-u i
     strimuje na GPU (glBufferSubData) - dinamicka geometrija u realnom
     vremenu, ne staticki mesh

c) Hijerarhija objekata sa animiranim dijelovima
   - Sunce -> Zemlja -> Mjesec i Sunce -> Jupiter: svako tijelo ima
     parent_index, orbitira oko roditelja (orbit_angle) i rotira oko
     sopstvene ose (spin_angle), oboje nezavisno animirano kroz vreme

d) Teksture van albedo teksture
   - Proceduralno generisana "night lights" (svjetla gradova) tekstura za
     Zemlju, koriscena iskljucivo emisivno na tamnoj strani planete -
     razlicita namena/upotreba u odnosu na albedo teksturu
   - Sve albedo teksture (Zemlja, Mjesec, Jupiter, Sunce) su takodje
     proceduralno generisane (multi-oktavni value-noise sa kosinusnom
     interpolacijom, razlicito mapiran u boje za svako tijelo), a ne
     ucitane sa diska

e) Post-processing pipeline
   - Cijela scena se prvo renderuje u FBO teksturu (scene_fbo), zatim
     prolazi kroz threshold -> blur (bloom) i threshold -> radijalni blur
     (god rays) grane koje dijele istu bright-masku, i na kraju se sve
     kompozituje nazad na ekran


5. Pokretanje
Projekat je zasnovan na RAFGL biblioteci sa vjezbi (Code::Blocks + MinGW).
Najlakse je otvoriti RAFGL.cbp u Code::Blocks-u i pokrenuti Build & Run,
isto kao projekti sa vjezbi. Alternativno, standardni RAFGL Makefile
(make build, pa make run) radi ako su GLFW biblioteke dostupne na sistemu.


6. Napomena
RAFGL biblioteka sa vjezbi nije mjenjana. Sav novi kod je u src/main_state.c
i u dodatnim header fajlovima (sphere_gen.h, proc_textures.h, postprocess.h,
asteroid_belt.h, starfield.h).
