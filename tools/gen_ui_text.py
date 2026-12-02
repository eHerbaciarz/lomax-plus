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
}
SONY = [('KWADRAT', 'KRZYŻYK', 'KÓŁKO', 'TRÓJKĄT'), ('CARRE', 'CROIX', 'ROND', 'TRIANGLE'),
        ('QUADRAT', 'KREUZ', 'KREIS', 'DREIECK'), ('QUADRATO', 'CROCE', 'CERCHIO', 'TRIANGOLO'),
        ('CUADRADO', 'CRUZ', 'CIRCULO', 'TRIANGULO')]
# najdluzsze wartosci stojace przy danej etykiecie (kontrola szerokosci)
WORST = {1: 5, 2: 2, 3: 7, 7: 10, 10: 13, 17: 10, 28: 11, 29: 2, 20: 9, 21: 9, 22: 9, 23: 9, 24: 9, 25: 9, 26: 9}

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
