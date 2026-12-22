#!/usr/bin/env python3
"""Lomax Plus - generuje src/ui_text.h: napisy menu w grze w 5 jezykach gry (CP1250).
Kolejnosc jezykow = numer jezyka w grze: 0 polski, 1 francuski, 2 niemiecki, 3 wloski, 4 hiszpanski.
Font gry: A-Z, cyfry, . , ! ? + - ' ( ) / : oraz polskie litery - dlatego bez akcentow
(jak w oryginalnych tekstach gry: CA, SCHOEN, PERCIO). Etykieta + wartosc <= 26 znakow."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANGS = ['PL', 'FR', 'DE', 'IT', 'ES']
# kolejnosc = enum U_* w mod.c
ITEMS = [
 ('WZNÓW GRĘ', 'REPRENDRE', 'FORTSETZEN', 'RIPRENDI', 'CONTINUAR'),
 ('PROPORCJE', "FORMAT D'ECRAN", 'BILDFORMAT', 'FORMATO SCHERMO', 'PROPORCION'),
 ('SKALA', 'ECHELLE', 'SKALIERUNG', 'SCALA', 'ESCALA'),
 ('FILTR', 'FILTRE', 'FILTER', 'FILTRO', 'FILTRO'),
 ('WYGŁADZANIE', 'LISSAGE', 'GLAETTUNG', 'SMUSSATURA', 'SUAVIZADO'),
 ('LICZNIK FPS', 'COMPTEUR FPS', 'FPS-ANZEIGE', 'CONTATORE FPS', 'CONTADOR FPS'),
 ('PEŁNY EKRAN', 'PLEIN ECRAN', 'VOLLBILD', 'SCHERMO INTERO', 'PANTALLA COMPLETA'),
 ('STEROWANIE', 'CONTROLE', 'STEUERUNG', 'CONTROLLO', 'CONTROL'),
 ('PAUZA W TLE', 'PAUSE EN FOND', 'PAUSE IM HINTERGRUND', 'PAUSA SENZA FOCUS', 'PAUSA EN SEGUNDO PLANO'),
 ('JĘZYK', 'LANGUE', 'SPRACHE', 'LINGUA', 'IDIOMA'),
 ('SLOT', 'EMPLACEMENT', 'SPEICHERSLOT', 'SLOT', 'RANURA'),
 ('ZAPISZ STAN', "SAUVER L'ETAT", 'ZUSTAND SPEICHERN', 'SALVA STATO', 'GUARDAR ESTADO'),
 ('WCZYTAJ STAN', "CHARGER L'ETAT", 'ZUSTAND LADEN', 'CARICA STATO', 'CARGAR ESTADO'),
 ('KLAWISZE...', 'CLAVIER...', 'TASTATUR...', 'TASTIERA...', 'TECLADO...'),
 ('WYJDŹ Z GRY', 'QUITTER LE JEU', 'SPIEL BEENDEN', 'ESCI DAL GIOCO', 'SALIR DEL JUEGO'),
 ('GRAFIKA...', 'GRAPHISMES...', 'GRAFIK...', 'GRAFICA...', 'GRAFICOS...'),
 ('POWRÓT', 'RETOUR', 'ZURUECK', 'INDIETRO', 'VOLVER'),
 ('RENDER', 'RENDU', 'RENDERER', 'RENDERING', 'RENDER'),
 ('RÓWNE PIKSELE', 'PIXELS ENTIERS', 'GANZE PIXEL', 'PIXEL INTERI', 'PIXELES ENTEROS'),
 ('PRZYCISKI PADA...', 'BOUTONS MANETTE...', 'PAD-TASTEN...', 'TASTI PAD...', 'BOTONES MANDO...'),
 ('SKOK', 'SAUT', 'SPRINGEN', 'SALTO', 'SALTAR'),
 ('STRZAŁ', 'TIR', 'SCHIESSEN', 'SPARO', 'DISPARAR'),
 ('AKCJA', 'ACTION', 'AKTION', 'AZIONE', 'ACCION'),
 ('HEŁM', 'CASQUE', 'HELM', 'ELMO', 'CASCO'),
 ('BIEG', 'COURSE', 'RENNEN', 'CORSA', 'CORRER'),
 ('WYBÓR', 'CHOIX', 'AUSWAHL', 'SCELTA', 'ELEGIR'),
 ('MENU', 'MENU', 'MENUE', 'MENU', 'MENU'),
 ('DOMYŚLNE', 'PAR DEFAUT', 'STANDARD', 'PREDEFINITI', 'PREDETERMINADO'),
 ('AUTOZAPIS', 'SAUV. AUTO', 'AUTOSPEICHER', 'AUTOSALVA', 'AUTOGUARDADO'),
 ('GŁOŚNOŚĆ MUZYKI', 'VOLUME MUSIQUE', 'MUSIKLAUTSTAERKE', 'VOLUME MUSICA', 'VOLUMEN MUSICA'),
 ('EKRAN', 'ECRANS', 'BILDSCHIRM', 'SCHERMO', 'PANTALLA'),
]
VALUES = {
 'yes':   ('TAK', 'OUI', 'JA', 'SI', 'SI'),
 'no':    ('NIE', 'NON', 'NEIN', 'NO', 'NO'),
 'f0':    ('BRAK', 'AUCUN', 'KEINER', 'NESSUNO', 'NINGUNO'),
 'f1':    ('LINIE', 'LIGNES', 'LINIEN', 'LINEE', 'LINEAS'),
 'f2':    ('CRT',) * 5,
 'f3':    ('SCALE2X',) * 5,
 'f4':    ('OSTRE', 'NET', 'SCHARF', 'NITIDO', 'NITIDO'),
 'pad':   ('PAD', 'MANETTE', 'GAMEPAD', 'PAD', 'MANDO'),
 'kbd':   ('KLAWIATURA', 'CLAVIER', 'TASTATUR', 'TASTIERA', 'TECLADO'),
 'title': ('MENU', 'MENU', 'MENUE', 'MENU', 'MENU'),
 'gfx':   ('GRAFIKA', 'GRAPHISMES', 'GRAFIK', 'GRAFICA', 'GRAFICOS'),
 'padt':  ('PRZYCISKI PADA', 'BOUTONS MANETTE', 'PAD-TASTEN', 'TASTI PAD', 'BOTONES MANDO'),
 'press': ('WCIŚNIJ...', 'APPUYEZ...', 'DRUECKEN...', 'PREMI...', 'PULSA...'),
 'empty': ('PUSTY', 'VIDE', 'LEER', 'VUOTO', 'VACIA'),
 'used':  ('ZAJĘTY', 'OCCUPE', 'BELEGT', 'OCCUPATO', 'OCUPADA'),
 'sc0':   ('PODWÓJNY', 'DOUBLE', 'DOPPELT', 'DOPPIO', 'DOBLE'),
 'sc1':   ('TYLKO GÓRA', 'HAUT SEUL', 'NUR OBEN', 'SOLO SOPRA', 'SOLO ARRIBA'),
 'sc2':   ('TYLKO DÓŁ', 'BAS SEUL', 'NUR UNTEN', 'SOLO SOTTO', 'SOLO ABAJO'),
}
SONY = [('KWADRAT', 'KRZYŻYK', 'KÓŁKO', 'TRÓJKĄT'), ('CARRE', 'CROIX', 'ROND', 'TRIANGLE'),
        ('QUADRAT', 'KREUZ', 'KREIS', 'DREIECK'), ('QUADRATO', 'CROCE', 'CERCHIO', 'TRIANGOLO'),
        ('CUADRADO', 'CRUZ', 'CIRCULO', 'TRIANGULO')]
# najdluzsze wartosci stojace przy danej etykiecie (kontrola szerokosci)
WORST = {30: 11, 1: 5, 2: 2, 3: 7, 7: 10, 10: 13, 17: 10, 28: 11, 29: 2, 20: 9, 21: 9, 22: 9, 23: 9, 24: 9, 25: 9, 26: 9}

def lit(s):
    b = s.encode('cp1250'); out = '"'; prev = False
    for ch in b:
        c = chr(ch)
        if ch < 0x80 and c not in '"\\':
            if prev and c in '0123456789abcdefABCDEF': out += '" "'
            out += c; prev = False
        else:
            out += '\\x%02X' % ch; prev = True
    return out + '"'

for i, row in enumerate(ITEMS):
    assert len(row) == 5, row
    for s in row:
        w = WORST.get(i, 3)
        assert len(s) + 1 + w <= 26, (s, w)
o = ['/* napisy menu w grze (CP1250) - generowane przez tools/gen_ui_text.py; [jezyk gry 0-4] */', '#define UI_NLANG 5']
o.append('static const char *const ui_lab[UI_NLANG][%d] = {' % len(ITEMS))
for L in range(5):
    o.append(' {' + ', '.join(lit(r[L]) for r in ITEMS) + '},')
o.append('};')
for k, v in VALUES.items():
    o.append('static const char *const ui_v_%s[UI_NLANG] = {%s};' % (k, ', '.join(lit(x) for x in v)))
o.append('static const char *const ui_sony[UI_NLANG][4] = {%s};' % ', '.join('{' + ', '.join(lit(x) for x in r) + '}' for r in SONY))
o.append('static const char *const ui_langs[5] = {"POLSKI", "FRANCAIS", "DEUTSCH", "ITALIANO", "ESPANOL"};')
open(os.path.join(ROOT, 'src', 'ui_text.h'), 'w').write('\n'.join(o) + '\n')
print('ui_text.h ok')

# ---------- komunikaty na ekranie (OSD) i gorny pasek menu: Unicode (UTF-16), z akcentami ----------
def wlit(s):
    out = 'L"'
    for ch in s:
        o = ord(ch)
        if o < 0x80 and ch not in '"\\':
            out += ch
        elif ch == '\t':
            out += '\\t'
        else:
            out += '\\x%04x' % o + '" L"'
    return out + '"'

MSG = [  # kolejnosc = enum M_* w mod.c
 ('M_RATIO',   'Proporcje %s', 'Format %s', 'Bildformat %s', 'Formato %s', 'Proporción %s'),
 ('M_NOGPU',   '%s niedostępny – GDI', '%s indisponible – GDI', '%s nicht verfügbar – GDI', '%s non disponibile – GDI', '%s no disponible – GDI'),
 ('M_SAVE_NA', 'Zapis stanu niedostępny', "Sauvegarde d'état indisponible", 'Speichern nicht verfügbar', 'Salvataggio non disponibile', 'Guardado no disponible'),
 ('M_SAVED',   'Zapisano stan %d', 'État %d sauvegardé', 'Zustand %d gespeichert', 'Stato %d salvato', 'Estado %d guardado'),
 ('M_SAVE_ERR','Błąd zapisu stanu %d', 'Erreur de sauvegarde %d', 'Fehler beim Speichern %d', 'Errore di salvataggio %d', 'Error al guardar %d'),
 ('M_LOAD_NA', 'Wczytanie stanu niedostępne', 'Chargement indisponible', 'Laden nicht verfügbar', 'Caricamento non disponibile', 'Carga no disponible'),
 ('M_NOSLOT',  'Brak zapisu w slocie %d', 'Emplacement %d vide', 'Platz %d ist leer', 'Slot %d vuoto', 'Ranura %d vacía'),
 ('M_NOAUTO',  'Brak autozapisu', 'Aucune sauvegarde auto', 'Keine Autospeicherung', 'Nessun salvataggio automatico', 'No hay autoguardado'),
 ('M_BADFILE', 'Zły lub stary plik zapisu', 'Fichier de sauvegarde invalide', 'Ungültige Speicherdatei', 'File di salvataggio non valido', 'Archivo de guardado no válido'),
 ('M_OTHERLVL','Zapis z innej planszy – wejdź na nią', "Sauvegarde d'un autre niveau – allez-y d'abord", 'Stand aus anderem Level – erst dorthin gehen', 'Salvataggio di un altro livello – raggiungilo prima', 'Guardado de otro nivel – ve allí primero'),
 ('M_LOADED',  'Wczytano stan %d', 'État %d chargé', 'Zustand %d geladen', 'Stato %d caricato', 'Estado %d cargado'),
 ('M_LOADAUTO','Wczytano autozapis', 'Sauvegarde auto chargée', 'Autospeicherung geladen', 'Salvataggio automatico caricato', 'Autoguardado cargado'),
 ('M_PADDEF',  'Pad: przyciski domyślne', 'Manette : boutons par défaut', 'Gamepad: Standardtasten', 'Gamepad: tasti predefiniti', 'Mando: botones por defecto'),
 ('M_CTRLPAD', 'Sterowanie: pad + klawiatura', 'Contrôle : manette + clavier', 'Steuerung: Gamepad + Tastatur', 'Controllo: gamepad + tastiera', 'Control: mando + teclado'),
 ('M_CTRLKBD', 'Sterowanie: klawiatura', 'Contrôle : clavier', 'Steuerung: Tastatur', 'Controllo: tastiera', 'Control: teclado'),
 ('M_RENDER',  'Render: %s', 'Rendu : %s', 'Renderer: %s', 'Rendering: %s', 'Render: %s'),
 ('M_SLOT',    'Slot %d', 'Emplacement %d', 'Platz %d', 'Slot %d', 'Ranura %d'),
]
# gorny pasek: ('p', sciezka pozycji) dla podmenu albo ('c', id) dla polecen
MENU = [
 ('p', (0,), '&Plik', '&Fichier', '&Datei', '&File', '&Archivo'),
 ('p', (1,), '&Język', '&Langue', '&Sprache', '&Lingua', '&Idioma'),
 ('p', (2,), '&Grafika', '&Graphismes', '&Grafik', '&Grafica', '&Gráficos'),
 ('p', (3,), '&Sterowanie', '&Contrôles', 'S&teuerung', '&Controlli', '&Controles'),
 ('p', (4,), '&Zapis stanu', 'Sauve&garde', 'Spiel&stand', '&Salvataggi', '&Estados'),
 ('p', (5,), 'Pomo&c', '&Aide', '&Hilfe', 'A&iuto', 'A&yuda'),
 ('p', (2, 0), '&Proporcje', "&Format d'écran", '&Bildformat', '&Formato schermo', '&Proporción'),
 ('p', (2, 1), '&Skala', '&Échelle', '&Skalierung', '&Scala', '&Escala'),
 ('p', (2, 2), '&Filtr', 'F&iltre', '&Filter', 'F&iltro', '&Filtro'),
 ('p', (2, 3), '&Render', '&Rendu', '&Renderer', '&Rendering', '&Render'),
 ('p', (3, 0), '&Klawiatura', '&Clavier', '&Tastatur', '&Tastiera', '&Teclado'),
 ('p', (3, 1), 'K&ontroler', 'C&ontrôleur', '&Eingabegerät', '&Dispositivo', '&Dispositivo'),
 ('p', (4, 4), 'S&lot', '&Emplacement', '&Platz', 'S&lot', '&Ranura'),
 ('c', 32782, '&Nowa gra', '&Nouvelle partie', '&Neues Spiel', '&Nuova partita', '&Nueva partida'),
 ('c', 32792, 'P&auza', '&Pause', '&Pause', '&Pausa', '&Pausa'),
 ('c', 32788, '&Wpisz hasło', '&Entrer le mot de passe', 'Pass&wort eingeben', '&Inserisci password', '&Introducir contraseña'),
 ('c', 32781, 'Wł&aściwości...', 'P&ropriétés...', '&Eigenschaften...', 'P&roprietà...', 'P&ropiedades...'),
 ('c', 32776, 'Wyjś&cie\tEsc', '&Quitter\tEsc', '&Beenden\tEsc', '&Esci\tEsc', '&Salir\tEsc'),
 ('c', 0x8020, '&4:3 (oryginał)\tF3', '&4:3 (original)\tF3', '&4:3 (Original)\tF3', '&4:3 (originale)\tF3', '&4:3 (original)\tF3'),
 ('c', 0x8021, '&16:9 (panoramiczny)\tF3', '&16:9 (large)\tF3', '&16:9 (Breitbild)\tF3', '&16:9 (panoramico)\tF3', '&16:9 (panorámico)\tF3'),
 ('c', 0x8055, '&Równe piksele', '&Pixels entiers', '&Ganzzahlige Skalierung', '&Pixel interi', '&Píxeles enteros'),
 ('c', 0x8040, '&Brak', '&Aucun', '&Keiner', '&Nessuno', '&Ninguno'),
 ('c', 0x8041, '&Linie (scanlines)', '&Lignes (scanlines)', '&Scanlines', '&Linee (scanlines)', '&Líneas (scanlines)'),
 ('c', 0x8044, '&Ostre piksele', '&Pixels nets', 'Sc&harf', '&Nitido', '&Nítido'),
 ('c', 0x8058, '&OpenGL (VSync, shadery)', '&OpenGL (VSync, shaders)', '&OpenGL (VSync, Shader)', '&OpenGL (VSync, shader)', '&OpenGL (VSync, shaders)'),
 ('c', 0x8059, '&Vulkan (VSync, shadery)', '&Vulkan (VSync, shaders)', '&Vulkan (VSync, Shader)', '&Vulkan (VSync, shader)', '&Vulkan (VSync, shaders)'),
 ('c', 0x8050, '&Wygładzanie', '&Lissage', '&Glättung', '&Smussatura', '&Suavizado'),
 ('c', 0x8051, 'Licznik &FPS', 'Compteur &FPS', '&FPS anzeigen', 'Mostra &FPS', 'Mostrar &FPS'),
 ('c', 0x8052, '&Pełny ekran\tF4', '&Plein écran\tF4', '&Vollbild\tF4', '&Schermo intero\tF4', '&Pantalla completa\tF4'),
 ('c', 0x8060, '&Ustaw klawisze...', '&Configurer le clavier...', '&Tastenbelegung...', '&Configura tastiera...', '&Configurar teclado...'),
 ('c', 0x8061, '&Klawiatura', '&Clavier', '&Tastatur', '&Tastiera', '&Teclado'),
 ('c', 0x8062, '&Pad', '&Manette', '&Gamepad', '&Gamepad', '&Mando'),
 ('c', 0x8064, 'P&rzyciski pada...', '&Boutons de la manette...', 'Game&pad-Tasten...', 'Tasti del &gamepad...', '&Botones del mando...'),
 ('c', 0x8063, 'Pa&uza w tle', 'Pause en a&rrière-plan', 'Pause im &Hintergrund', 'Pausa in &background', 'Pausa en segundo &plano'),
 ('c', 0x8070, '&Zapisz stan\tF5', "&Sauvegarder l'état\tF5", 'Zustand &speichern\tF5', '&Salva stato\tF5', '&Guardar estado\tF5'),
 ('c', 0x8071, '&Wczytaj stan\tF9', "&Charger l'état\tF9", 'Zustand &laden\tF9', '&Carica stato\tF9', '&Cargar estado\tF9'),
 ('c', 0x8076, 'Wczytaj &autozapis', 'Charger la sauvegarde &auto', '&Autospeicherung laden', 'Carica salvataggio &automatico', 'Cargar &autoguardado'),
 ('c', 32789, '&Spis treści', '&Sommaire', '&Inhalt', '&Sommario', '&Contenido'),
 ('c', 32790, '&Informacje', '&Informations', 'I&nformationen', '&Informazioni', '&Información'),
 ('c', 32791, '&O grze Lomax...', '&À propos de Lomax...', '&Über Lomax...', 'Informazioni &su Lomax...', '&Acerca de Lomax...'),
]
for n in range(4):   # Slot 1-4
    MENU.append(('c', 0x8072 + n) + tuple('&%s %d' % (w, n + 1) for w in ('Slot', 'Emplacement', 'Platz', 'Slot', 'Ranura')))

o = ['/* komunikaty i gorny pasek menu (UTF-16) - generowane przez tools/gen_ui_text.py */']
o.append('enum { ' + ', '.join(m[0] for m in MSG) + ', M_N };')
o.append('static const unsigned short *const ui_msg[UI_NLANG][M_N] = {')
for L in range(5):
    o.append(' {' + ', '.join('(const unsigned short *)' + wlit(m[1 + L]) for m in MSG) + '},')
o.append('};')
o.append('#define MENU_N %d' % len(MENU))
o.append('static const struct { char kind, depth; unsigned short a, b; } ui_menu_key[MENU_N] = {')
for m in MENU:
    if m[0] == 'p':
        path = m[1]
        o.append(" {'p', %d, %d, %d}," % (len(path), path[0], path[1] if len(path) > 1 else 0))
    else:
        o.append(" {'c', 0, 0x%x, 0}," % m[1])
o.append('};')
o.append('static const unsigned short *const ui_menu_txt[UI_NLANG][MENU_N] = {')
for L in range(5):
    o.append(' {' + ', '.join('(const unsigned short *)' + wlit(m[2 + L]) for m in MENU) + '},')
o.append('};')
open(os.path.join(ROOT, 'src', 'ui_text2.h'), 'w', encoding='ascii').write('\n'.join(o) + '\n')
print('ui_text2.h ok')
