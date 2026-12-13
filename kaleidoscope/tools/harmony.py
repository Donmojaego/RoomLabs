"""Kaleidoscope — banque d'harmonies par style (suites d'accords réelles, en chiffres romains).

Notation d'un accord : degré + qualité + « :temps » (4 temps par défaut = 1 mesure).
  Degrés relatifs à la tonique : I II III IV V VI VII (b ou # devant pour l'altération).
  Majuscule = accord majeur, minuscule = accord mineur.
  Qualités : 7, maj7, 9, maj9, 11, 13, 6, 69, sus2, sus4, 7sus4, 9sus4, add9, dim, dim7, m7b5 (ø), 7b9, 7#9, aug.
  Basse : « /3 » (tierce à la basse), « /5 », « /b7 », ou « /N » N = demi-tons au-dessus de la tonique de l'accord.
Chaque suite est jouée en boucle sur la longueur demandée (1 à 8 mesures). Le mode (« maj » ou « min »)
choisit la gamme de la mélodie quand l'utilisateur ne l'impose pas.

Sources de théorie consultées (12/2026) : motifkit.com (afrobeats, gospel, bossa / city pop),
thesonicsecrets.com (R&B), chordprogressions.org, tab-logic.com, beatkey.app, documents sur le sébène
(cycles I–IV–I–V, « sept-sept » IV–V), dépôt BenLeon2001/Free-Chord-Progressions (libre de droits, EDM / hip-hop / reggae).
Ce fichier contient des suites d'accords (non protégeables), aucune mélodie ni fichier MIDI tiers.
"""

H = {
    # ---------------- Hip-hop & trap ----------------
    "trap": ("min", [
        "i:4 bVI:4 bIII:4 bVII:4", "i:8 bVI:4 v:4", "i:4 iv:4 bVI:4 V7:4", "i:4 i:4 bII:4 bII:4",
        "i:4 bVI:4 iv:4 V:4", "i9:4 bVImaj7:4 iv7:4 v7:4", "i:4 bVII:4 bVI:4 V7b9:4", "i:2 bII:2 i:4 bVI:4 V:4"]),
    "rap": ("min", [
        "i7:4 iv7:4 i7:4 bVI7:4", "i9:4 iv9:4 i9:4 v7:4", "i7:8 bVImaj7:8", "ii7:4 V7:4 i7:8",
        "i:4 bVII:4 bVI:4 bVII:4", "i7:4 bIIImaj7:4 bVImaj7:4 V7:4"]),
    "drill": ("min", [
        "i:4 bVI:4 bII:4 V:4", "i:4 bII:4 i:4 V:4", "i:8 bVI:4 V7b9:4", "i:4 iv:4 bII:4 V:4",
        "i:4 bVI:4 bVII:4 V:4", "i:2 bII:2 bVI:4 V:8"]),
    "afrotrap": ("min", ["i:4 bVI:4 bVII:4 i:4", "i:4 iv:4 bVII:4 bIII:4", "i:4 bVII:4 iv:4 v:4", "i9:4 iv9:4 bVIImaj7:4 bIIImaj7:4"]),
    "detroit": ("min", ["i:4 bVI:4 i:4 bII:4", "i:8 bVI:4 V:4", "i:4 iv:4 bVI:4 V:4", "i:2 i:2 bII:4 i:4 V7b9:4"]),
    "clubnl": ("min", ["i:4 bVII:4 bVI:4 bVII:4", "i:4 iv:4 bVII:4 bIII:4", "vi:4 IV:4 I:4 V:4", "i:4 bIII:4 bVII:4 iv:4"]),
    "luxe": ("min", ["i9:4 bVImaj7:4 iv9:4 V7#9:4", "imaj7:4 iv9:4 bVImaj7:4 bIImaj7:4", "i9:4 bIIImaj7:4 bVImaj7:4 V7b9:4", "iv9:4 v7:4 i9:8"]),
    "intello": ("maj", ["IImaj7:4 ii7:4 iii7:4 VI7:4", "ii9:4 V13:4 Imaj9:4 vi9:4", "Imaj7:4 iii7:4 vi7:4 II7:4", "IVmaj7:4 iii7:4 ii7:4 Imaj7:4"]),
    "emo": ("maj", ["I:4 V:4 vi:4 IV:4", "vi:4 IV:4 I:4 V:4", "IV:4 I:4 V:4 vi:4", "I:4 iii:4 IV:4 iv:4"]),
    # ---------------- R&B & soul ----------------
    "rnb": ("maj", [
        "IVmaj7:4 iii7:4 ii7:4 Imaj7:4", "ii9:4 V13:4 Imaj9:4 vi9:4", "bVImaj7:4 V7:4 i7:8", "vi9:4 ii9:4 V7sus4:2 V7:2 Imaj9:4",
        "Imaj7:4 vi7:4 ii7:4 V7:4", "IVmaj9:4 V/4:4 iii7:4 vi9:4", "ii7:4 iii7:4 IVmaj7:4 V7sus4:4", "bVI:4 bVII:4 i:8"]),
    "soul": ("maj", [
        "I:4 vi7:4 ii7:4 V7:4", "Imaj7:4 I7:4 IVmaj7:4 iv7:4", "ii7:4 V7:4 Imaj7:4 VI7:4", "I:4 iii7:4 IV:4 V7sus4:2 V7:2",
        "IV:4 V/4:4 iii7:4 vi7:4", "I:2 I/3:2 IV:2 iv:2 I:8"]),
    "neosoul": ("maj", [
        "IVmaj9:4 iii7:4 vi9:4 Imaj9:4", "ii9:4 V13sus4:4 Imaj9:4 VI7#9:4", "Imaj9:4 bIIImaj7:4 ii9:4 V13:4",
        "vi9:4 V/vi:0 iii9:4 IVmaj9:4 V9sus4:4", "ii11:4 bIImaj7:4 Imaj9:8", "IVmaj7:4 #ivm7b5:4 iii7:4 VI7b9:4 ii9:4 V13:4 Imaj9:8",
        "i9:4 iv9:4 bVIImaj7:4 bIIImaj7:4", "Imaj7:2 II7:2 ii7:2 V7:2 iii7:2 VI7:2 ii9:2 V13:2"]),
    "gospel": ("maj", [
        "Imaj7:4 VI7:4 ii7:4 V7:4", "I:4 I/3:4 IV:4 iv:4", "I:4 IV:4 V9sus4:4 I:4", "ii9:4 V9:4 Imaj9:8",
        "I:2 #idim7:2 ii7:2 V7:2 I:8", "I:4 IV/1:4 I:4 V:4", "IV:2 iv6:2 I/5:2 VI7:2 ii7:2 V7:2 I:4",
        "Imaj9:4 iii7:2 VI7b9:2 ii9:4 V13sus4:2 V13:2"]),
    # ---------------- Afro ----------------
    "afrolove": ("maj", ["I:4 IV:4 V:4 IV:4", "I:4 ii:4 V:4 IV:4", "I9:4 IV9:4 V9:4 IV9:4", "vi:4 IV:4 I:4 V:4", "Imaj7:4 iii7:4 vi7:4 IVmaj7:4"]),
    "afrobeat": ("maj", [
        "I:4 IV:4 V:4 IV:4", "I:4 ii:4 V:4 IV:4", "i:4 bVII:4 bVI:4 i:4", "i:4 bVII:4 i:4 bVII:4", "i:4 iv:4 bVII:4 i:4",
        "I9:4 IV9:4 V9:4 IV9:4", "ii7:4 V:4 I:4 vi7:4", "i7:8 iv7:8"]),
    "amapiano": ("min", [
        "i9:4 iv9:4 bVIImaj7:4 bIIImaj7:4", "ii9:4 V9:4 Imaj9:4 vi9:4", "i9:8 iv9:8", "IVmaj9:4 iii7:4 vi9:4 V9sus4:4",
        "i7:4 bVImaj7:4 iv9:4 V7#9:4", "vi9:4 IVmaj9:4 Imaj9:4 V9:4"]),
    "afrorumba": ("maj", ["I:4 IV:4 I:4 V:4", "I:4 V:4 I:4 IV:4", "I:2 IV:2 V:2 IV:2", "I:4 vi:4 IV:4 V:4"]),
    "rumbacongo": ("maj", [
        "I:4 IV:4 I:4 V:4", "I:4 IV:4 V:4 IV:4 I:8", "I:4 vi:4 IV:4 V7:4", "I:4 V:4 IV:4 V:4", "IV:2 V:2 IV:2 V:2",
        "I:4 iii:4 IV:4 V:4", "I:8 IV:4 V:4", "vi:4 IV:4 V:4 I:4"]),
    "sebene": ("maj", ["I:2 IV:2 I:2 V:2", "IV:2 V:2 IV:2 V:2", "I:2 IV:2 V:2 IV:2", "I:4 V:4", "I:2 vi:2 IV:2 V:2"]),
    "coupedecale": ("maj", ["I:4 IV:4 V:4 IV:4", "vi:4 IV:4 I:4 V:4", "I:4 V:4 vi:4 IV:4", "i:4 bVII:4 bVI:4 bVII:4"]),
    # ---------------- Caraïbes ----------------
    "zouk": ("min", ["i:4 iv:4 bVII:4 bIII:4", "vi:4 IV:4 I:4 V:4", "i:4 bVI:4 bIII:4 bVII:4", "ii7:4 V7:4 Imaj7:4 vi7:4", "i9:4 iv9:4 v7:4 i9:4", "IVmaj7:4 V:4 iii7:4 vi7:4"]),
    "kompa": ("maj", ["I:4 vi:4 ii:4 V:4", "ii7:4 V7:4 Imaj7:4 vi7:4", "I:4 IV:4 V:4 IV:4", "i:4 iv:4 V7:4 i:4", "Imaj7:4 vi7:4 ii7:4 V7:4"]),
    "reggae": ("maj", [
        "I:4 IV:4 I:4 V:4", "I:4 V:4 vi:4 IV:4", "i:4 iv:4 i:4 v:4", "i:4 bVII:4 bVI:4 bVII:4", "I:4 ii:4 IV:4 V:4",
        "i:8 iv:8", "vi:4 IV:4 V:4 I:4", "ii:4 V:4 I:8"]),
    "ragga": ("min", ["i:4 bVII:4 bVI:4 bVII:4", "i:4 iv:4 bVII:4 i:4", "i:8 bVI:4 bVII:4", "i:4 v:4 iv:4 i:4"]),
    "dancehall": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:4 iv:4 bVII:4 bIII:4", "i:8 bVII:8", "vi:4 IV:4 I:4 V:4", "i:4 bVII:4 bVI:4 V:4"]),
    "shatta": ("min", ["i:4 bII:4 i:4 bVII:4", "i:8 bVI:8", "i:4 bVI:4 bVII:4 i:4", "i:4 iv:4 bII:4 V:4"]),
    "bouyon": ("maj", ["I:4 V:4 vi:4 IV:4", "I:4 IV:4 V:4 IV:4", "vi:4 IV:4 I:4 V:4", "I:2 V:2 vi:2 IV:2"]),
    "bombaton": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:4 iv:4 bVII:4 bIII:4", "i:4 bVII:4 bVI:4 bVII:4"]),
    # ---------------- Latino ----------------
    "reggaeton": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:4 bVII:4 bVI:4 bVII:4", "vi:4 IV:4 I:4 V:4", "i:4 iv:4 bVII:4 bIII:4", "i:4 bVI:4 bVII:4 i:4"]),
    "bailefunk": ("min", ["i:8 i:8", "i:4 bVI:4 bVII:4 i:4", "i:4 bII:4 i:4 bII:4"]),
    "latino": ("min", ["i:4 bVII:4 bVI:4 V:4", "i:4 iv:4 V7:4 i:4", "I:4 IV:4 V7:4 I:4", "ii7:4 V7:4 Imaj7:4 VI7:4", "i:4 bVI:4 bVII:4 V7:4"]),
    "bossa": ("maj", [
        "ii7:4 V7:4 Imaj7:8", "Imaj7:4 II7:4 bII7:4 Imaj7:4", "bIImaj7:4 Imaj7:4", "Imaj7:4 vi7:4 ii7:4 V7:4",
        "ii7:4 V7b9:4 iii7:2 VI7:2 ii7:2 V7:2", "Imaj7:4 I7:4 IVmaj7:4 iv7:4", "iii7:4 VI7:4 ii7:4 V7:4", "Imaj9:4 bIIImaj7:4 ii9:4 V13:4"]),
    # ---------------- Club & électro ----------------
    "ukg": ("min", ["i9:4 iv9:4 bVImaj7:4 V7#9:4", "ii9:4 V13:4 Imaj9:4 vi9:4", "i7:4 bVII7:4 bVImaj7:4 bVII:4", "IVmaj9:4 V:4 iii7:4 vi9:4"]),
    "twostep": ("min", ["i9:4 iv9:4 bVIImaj7:4 bIIImaj7:4", "ii9:4 V13:4 Imaj9:8", "i7:4 bVImaj7:4 iv9:4 V7sus4:4"]),
    "electro": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:8 bVI:8", "i:4 bVII:4 bVI:4 V:4", "i:4 iv:4 bVI:4 bVII:4"]),
    "electrohouse": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "vi:4 IV:4 I:4 V:4", "i:4 bVII:4 bVI:4 bVII:4", "IV:4 V:4 vi:4 I:4"]),
    "techno": ("min", ["i:16", "i:8 bVII:8", "i:8 bVI:8", "i:4 i:4 bII:4 i:4"]),
    "minimal": ("min", ["i:16", "i:8 iv:8", "i7:8 bVII:8"]),
    "dubstep": ("min", ["i:4 bVI:4 bIII:4 V:4", "i:8 bII:8", "i:4 bVI:4 iv:4 V:4", "i:4 bVII:4 bVI:4 V7b9:4"]),
    "club": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "vi:4 IV:4 I:4 V:4", "i:4 iv:4 bVI:4 bVII:4", "IV:4 I:4 V:4 vi:4"]),
    "clubenergy": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:4 bVII:4 bVI:4 bVII:4", "i:2 bVI:2 bIII:2 bVII:2"]),
    # ---------------- Pop & rock ----------------
    "pop": ("maj", ["I:4 V:4 vi:4 IV:4", "vi:4 IV:4 I:4 V:4", "I:4 vi:4 IV:4 V:4", "IV:4 I:4 V:4 vi:4", "I:4 IV:4 vi:4 V:4", "I:4 iii:4 IV:4 V:4", "ii:4 IV:4 I:4 V:4", "I:4 V/3:4 vi:4 IV:4"]),
    "poprock": ("maj", ["I:4 V:4 vi:4 IV:4", "I:4 IV:4 V:4 IV:4", "I:4 bVII:4 IV:4 I:4", "vi:4 IV:4 I:4 V:4", "IV:4 V:4 vi:4 I:4"]),
    "rock": ("maj", [
        "I5:4 bVII5:4 IV5:4 I5:4", "I5:4 IV5:4 V5:4 IV5:4", "i5:4 bVI5:4 bVII5:4 i5:4", "I:4 bIII:4 IV:4 I:4", "I:2 bVII:2 IV:4 I:8",
        "i5:4 bIII5:4 bVII5:4 IV5:4", "I:4 V:4 IV:4 IV:4", "I:4 bVI:4 bVII:4 I:4"]),
    "alternative": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "I:4 iii:4 IV:4 iv:4", "vi:4 IV:4 I:4 V:4", "Imaj7:4 IVmaj7:4", "i:4 bVII:4 IV:4 IV:4"]),
    "variete": ("maj", ["I:4 vi:4 IV:4 V:4", "vi:4 ii:4 V:4 I:4", "I:4 V/3:4 vi:4 I/5:4 IV:4 I/3:4 ii:4 V:4", "i:4 iv:4 V7:4 i:4", "I:4 iii:4 vi:4 IV:4"]),
    "seventies": ("min", ["i7:4 iv7:4 i7:4 bVII7:4", "i7:8 IV7:8", "ii7:4 V7:4 Imaj7:4 vi7:4", "Imaj7:4 IVmaj7:4", "i9:4 IV9:4"]),
    "eighties": ("maj", ["I:4 V:4 vi:4 IV:4", "vi:4 IV:4 I:4 V:4", "I:4 bVII:4 IV:4 I:4", "IV:4 V:4 iii:4 vi:4"]),
    # ---------------- Jazz, classique & ambiances ----------------
    "jazz": ("maj", [
        "ii7:4 V7:4 Imaj7:8", "Imaj7:4 vi7:4 ii7:4 V7:4", "iii7:4 VI7:4 ii7:4 V7:4", "ii7:2 V7:2 iii7:2 VI7:2 ii7:2 V7:2 Imaj7:4",
        "Imaj7:4 I7:4 IVmaj7:4 #ivm7b5:4 iii7:4 VI7b9:4 ii7:4 V7b9:4", "ii7:4 bII7:4 Imaj7:8", "Imaj7:4 bIIImaj7:4 bVImaj7:4 bIImaj7:4"]),
    "classique": ("maj", ["I:4 IV:4 V:4 I:4", "I:4 V:4 vi:4 iii:4 IV:4 I:4 IV:4 V:4", "i:4 iv:4 V7:4 i:4", "I:4 ii:4 V7:4 I:4", "i:4 VII:4 bVI:4 V:4"]),
    "lofi": ("maj", ["ii9:4 V13:4 Imaj9:4 vi9:4", "IVmaj7:4 iii7:4 vi7:4 Imaj7:4", "Imaj7:4 vi7:4 ii7:4 V7:4", "i9:4 iv9:4 bVIImaj7:4 bIIImaj7:4", "IVmaj7:4 iv7:4 iii7:4 VI7:4"]),
    "planante": ("maj", ["Imaj7:8 IVmaj7:8", "Imaj9:8 vi9:8", "IVmaj7:4 V:4 vi7:8", "Isus2:8 IVadd9:8"]),
    "triste": ("min", ["i:4 bVI:4 bIII:4 bVII:4", "i:4 iv:4 bVI:4 V:4", "i:4 v:4 bVI:4 bIII:4", "iv:4 i:4 bVI:4 V7:4"]),
    "joyeuse": ("maj", ["I:4 IV:4 V:4 I:4", "I:4 V:4 vi:4 IV:4", "I:4 vi:4 ii:4 V:4", "IV:4 V:4 I:4 I:4"]),
    # ---------------- Monde ----------------
    "oriental": ("min", ["i:4 bII:4 i:4 bII:4", "i:4 bVII:4 bVI:4 V:4", "i:8 iv:4 V:4", "I:4 bII:4 I:8"]),
    "asiatique": ("min", ["i:8 bVI:8", "i:4 bVII:4 bVI:4 bVII:4", "IV:4 V:4 iii:4 vi:4"]),
    "hindoue": ("maj", ["I:16", "I:8 bII:8", "I:8 bVII:8"]),
    "world": ("maj", ["I:4 IV:4 V:4 IV:4", "i:4 bVII:4 i:4 bVII:4", "I:4 bVII:4 IV:4 I:4"]),
    "guerre": ("min", ["i:4 bVI:4 bVII:4 i:4", "i:8 bVI:4 V:4", "i:4 iv:4 V:4 i:4"]),
    # ---------------- Nouveaux styles (12/2026) ----------------
    "blues": ("maj", ["I7:16 IV7:8 I7:8 V7:4 IV7:4 I7:4 V7:4", "I7:4 IV7:4 I7:8 IV7:8 I7:8 V7:4 IV7:4 I7:8",
                      "i7:16 iv7:8 i7:8 bVI7:4 V7:4 i7:8", "I7:4 IV7:4 I7:4 V7:4"]),
    "edm": ("min", ["vi:4 IV:4 I:4 V:4", "i:4 bVI:4 bIII:4 bVII:4", "IV:4 V:4 vi:4 I:4", "i:4 bVII:4 bVI:4 bVII:4",
                    "vi:4 V:4 IV:4 V:4", "i:4 bIII:4 bVII:4 iv:4", "IV:4 I:4 V:4 vi:4"]),
    "highlife": ("maj", ["I:4 IV:4 V:4 IV:4", "I:4 V:4 I:4 IV:4", "I:2 IV:2 V:2 I:2", "I:4 ii:4 V:4 I:4"]),
    "ndombolo": ("maj", ["I:2 IV:2 I:2 V:2", "IV:2 V:2 IV:2 V:2", "I:2 IV:2 V:2 IV:2", "I:2 vi:2 IV:2 V:2"]),
    "citypop": ("maj", ["Imaj7:4 vi7:4 ii7:4 V7:4", "Imaj7:4 V7b5:4 Imaj7:8", "Imaj9:4 bIIImaj7:4 ii9:4 V13:4", "IVmaj7:4 iii7:4 vi7:4 V/IV:0 ii7:4 V7sus4:4"]),
}

QUAL = {  # intervalles au-dessus de la fondamentale (majuscule, minuscule)
    "": ((0, 4, 7), (0, 3, 7)), "5": ((0, 7, 12), (0, 7, 12)), "7": ((0, 4, 7, 10), (0, 3, 7, 10)), "maj7": ((0, 4, 7, 11), (0, 3, 7, 11)),
    "9": ((0, 4, 7, 10, 14), (0, 3, 7, 10, 14)), "maj9": ((0, 4, 7, 11, 14), (0, 3, 7, 11, 14)), "11": ((0, 4, 7, 10, 14, 17), (0, 3, 7, 10, 14, 17)),
    "13": ((0, 4, 10, 14, 21), (0, 3, 10, 14, 21)), "6": ((0, 4, 7, 9), (0, 3, 7, 9)), "69": ((0, 4, 9, 14), (0, 3, 9, 14)),
    "sus2": ((0, 2, 7), (0, 2, 7)), "sus4": ((0, 5, 7), (0, 5, 7)), "7sus4": ((0, 5, 7, 10), (0, 5, 7, 10)), "9sus4": ((0, 5, 10, 14), (0, 5, 10, 14)),
    "13sus4": ((0, 5, 10, 14, 21), (0, 5, 10, 14, 21)), "add9": ((0, 4, 7, 14), (0, 3, 7, 14)), "dim": ((0, 3, 6), (0, 3, 6)), "dim7": ((0, 3, 6, 9), (0, 3, 6, 9)),
    "m7b5": ((0, 3, 6, 10), (0, 3, 6, 10)), "7b9": ((0, 4, 10, 13), (0, 3, 10, 13)), "7#9": ((0, 4, 10, 15), (0, 3, 10, 15)), "aug": ((0, 4, 8), (0, 4, 8)),
    "7b5": ((0, 4, 6, 10), (0, 3, 6, 10)),
}
DEG = {"I": 0, "II": 2, "III": 4, "IV": 5, "V": 7, "VI": 9, "VII": 11}
DEG_MIN = {"I": 0, "II": 2, "III": 3, "IV": 5, "V": 7, "VI": 8, "VII": 10}   # en mode mineur, les degrés suivent la gamme mineure


def chord(tok, mode):
    import re
    num, _, beats = tok.partition(":"); beats = int(beats) if beats else 4
    body, _, bass = num.partition("/")
    m = re.match(r"^([b#]?)([IViv]+)(.*)$", body)
    if not m: raise ValueError(tok)
    acc, rn, q = m.groups()
    minor = rn.islower(); base = (DEG_MIN if mode == "min" else DEG)[rn.upper()]
    root = (base + (-1 if acc == "b" else 1 if acc == "#" else 0)) % 12
    if q in ("ø", "ø7"): q = "m7b5"
    if q.startswith("dim"): minor = True
    iv = list(QUAL[q][1 if minor else 0])
    b = 0
    if bass:
        if bass in ("3",): b = iv[1]
        elif bass == "5": b = 7
        elif bass == "b7": b = 10
        elif bass.lstrip("-").isdigit(): b = int(bass) % 12
        else:  # basse sur un degré (« V/4 » = basse sur IV, « IV/1 » = basse sur I)
            try: b = ((DEG if mode != "min" else DEG_MIN)[{"1": "I", "4": "IV"}.get(bass, bass.upper())] - root) % 12
            except Exception: b = 0
    return root, iv, beats, b


def table():
    """-> (liste des suites par style, liste d'accords à plat) pour Styles.inc"""
    out = {}
    for sid, (mode, progs) in H.items():
        L = []
        for p in progs:
            toks = [t for t in p.split() if not t.endswith(":0")]
            import re
            # mode de chaque suite : mineur si la tonique « i » (minuscule) y figure, sinon majeur
            pm = "min" if any(re.match(r"^i(?![iv])", t) for t in toks) else "maj"
            L.append((pm, [chord(t, pm) for t in toks]))
        out[sid] = (mode, L)
    return out


if __name__ == "__main__":
    t = table(); n = sum(len(v[1]) for v in t.values()); c = sum(len(x) for v in t.values() for x in v[1])
    print(len(t), "styles,", n, "suites,", c, "accords")


# =============================================================================
# Grooves d'accompagnement et rythmes de mélodie propres à chaque style (12/2026)
#
# Groove = « basse | accords », 16 pas (une mesure) ou 32 pas (deux mesures), un pas = une double-croche.
#   Basse  : R fondamentale, F quinte, O octave, T tierce, A approche (demi-ton sous l'accord suivant), - tenue, . silence
#   Accords: C accord court, L accord tenu, k « skank » (très court, étouffé), 1-4 note de l'accord (arpège, de la plus grave
#            à la plus aiguë), H note la plus haute + octave, - tenue, . silence
# Mélodie = liste de motifs d'une mesure : « x » attaque, « - » tenue, « . » silence (16 pas) ;
#           préfixe « t: » = 12 pas en triolets de croches.
# Idiome  = manière de choisir les hauteurs :
#   « ligne » (par défaut), « arpege » (guitare solo du sébène : notes de l'accord en cascade, aigu),
#   « repete » (trap/drill : note répétée puis saut), « blues » (notes bleues b3/b5/b7 et glissés),
#   « appel » (question-réponse courte, afro / highlife), « gospel » (broderies et montées vers la tonique),
#   « chant » (reggae/dancehall : peu de notes, sur les contretemps), « run » (EDM : motif court répété, gros saut).
# =============================================================================
G = {
    # hip-hop & trap
    "trap":      (["R-------........|L---------------", "R--.....R---....|L-------L-------"], ["t:x.xx.xx.x..", "t:xxxx..xx....", "x.x.x.....x.x..."], "repete"),
    "rap":       (["R---..R.....R...|C...C.....C.....", "R-.R..R-....R...|L-------....C..."], ["x..x..x...x.x...", "..x.x...x.x...x."], "ligne"),
    "drill":     (["R--.....R--..A..|L---------------", "R-----R.....R---|L-------L-------"], ["t:x.xx.x.xx.x", "t:xx.x..xx.x..", "x..x..x..x..x..."], "repete"),
    "afrotrap":  (["R..R..R...R..R..|..C..C....C..C..", "R..R..R.R..R....|1.2.3.2.1.2.3.2."], ["x..x..x...x.x...", "..x..x..x...x..."], "appel"),
    "detroit":   (["R.....R...R.....|C.....C...C.....", "R--.R---R--.....|L-------L-------"], ["x.x.x...x.x.x...", "t:x.xx.xx.x.x"], "repete"),
    "clubnl":    (["R..R..R.R..R..R.|...C..C....C..C.", "R..R..R.R..R..R.|C..C..C.C..C..C."], ["x..x..x.x..x..x.", "..x..x..x.x....."], "chant"),
    "luxe":      (["R-------F-------|L---------------", "R-------R---A---|L-------L-------"], ["x---..x.x---....", "..x-x-x---......"], "ligne"),
    "intello":   (["R...F...R.A.R...|L.....C...C.....", "R..R....F..F....|C..C.......C...."], ["x.x...x.x.x.....", "..x.x.x...x.x..."], "ligne"),
    "emo":       (["R.R.R.R.R.R.R.R.|C-C-C-C-C-C-C-C-"], ["x.x.x.x-x.x.x---", "x---x.x.x---x..."], "ligne"),
    # R&B & soul
    "rnb":       (["R-------...R-A--|L---------------", "R-----R.....F---|L-------...C----"], ["x--.x.x.x---....", "..x.x-x...x.x-..", "t:x.xx.x-x..."], "ligne"),
    "soul":      (["R..R..F.R..R..A.|..C...C...C...C.", "R-..R-..F-..R-..|L---....L---...."], ["x.x...x.x.x.x...", "..x.x.x---......"], "gospel"),
    "neosoul":   (["R-..R...F..R..A.|L.....C...C..C..", "R---..R.....A---|C.....C.....C..."], ["x.x..xx.x---....", "..x.x..x.x.x-...", "t:x-x.x-xx...."], "ligne"),
    "gospel":    (["R-..R...F...R-A-|L---..C...C.L---", "R...R...F...O...|C.C...C.C.C...C."], ["x.x.x---x.x.x...", "..x.x.x.x-x-x---"], "gospel"),
    # afro
    "afrolove":  (["R..R..R...F.....|..C..C...C..C...", "R..R....R..R....|1.2.3.2.1.2.3.2."], ["..x.x...x.x.....", "x..x..x...x....."], "appel"),
    "afrobeat":  (["R..R..R...F..R..|..C..C....C..C..", "R..R..R.R..R.A..|1.3.2.3.1.3.2.3."], ["x..x..x...x.x...", "..x.x...x..x...."], "appel"),
    "amapiano":  (["R...............|L-------L-------", "R.....R.......R.|C-..C-....C-..C."], ["x.x...x.x.......", "..x-x...x---...."], "ligne"),
    "afrorumba": (["R..F..R.R..F..R.|1.3.2.3.4.3.2.3.", "R..F..R.R..F..R.|C.kC.k.C.kC.k.C."], ["x.x.xx.x.x.x....", "..x.x.x...x.x..."], "arpege"),
    "rumbacongo":(["R..F..R.R..F..R.|1.3.2.3.4.3.2.3.", "R...F...R...F...|C.k.C.k.C.k.C.k."], ["x.x.x...x.x.x...", "x--.x.x.x---....", "..x.x.x.x.x....."], "arpege"),
    "sebene":    (["R.R.F.R.R.R.F.R.|1234342312343423", "R.RRF.R.R.RRF.R.|4321234343212343"], ["xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.xx", "xx.xxx.xxx.xxx.x"], "arpege"),
    "ndombolo":  (["R.R.F.R.R.R.F.R.|1234342312343423", "R.RRF.R.R.RRF.R.|4321234343212343"], ["xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.xx"], "arpege"),
    "highlife":  (["R..R..F.R..R..F.|1.3.2.3.1.3.2.3.", "R..F..R.R..F..R.|..C..C..C..C..C."], ["x.x.x.x.x...x...", "..x.x.x.x.x....."], "appel"),
    "coupedecale":(["R.R.R.R.R.R.R.R.|..C...C...C...C.", "R..R..R.R..R..R.|C..C..C.C..C..C."], ["x.x.x.x.x.x.....", "xx.xx.x.x......."], "chant"),
    # caraïbes
    "zouk":      (["R..R..R.R...R...|C..C..C.C...C...", "R-.R-.R.R-.R-.R.|L-------L-------"], ["x..x..x.x.x.....", "..x.x.x---x....."], "ligne"),
    "kompa":     (["R...R..FR...R..F|..C...C...C...C.", "R..R..R.R...R...|.C.C.C.C.C.C.C.C"], ["x.x.x.x.x.x.....", "..x.x...x.x.x..."], "ligne"),
    "reggae":    (["R---..F.R---....|....k.......k...", "R...R.F.....R.A.|....k.k.....k.k."], ["....x.x.....x.x.", "x.....x...x.x...", "..x.....x.x....."], "chant"),
    "ragga":     (["R..R..R.R..R..R.|....k.......k...", "R...R.......R...|..k...k...k...k."], ["x.x.x.x.x.x.x...", "xx.x.xx.x......."], "chant"),
    "dancehall": (["R..R..R.R..R..R.|...C..C....C..C.", "R..R..R...R.R...|C..C..C...C.C..."], ["x..x..x...x.....", "..x..x..x.x....."], "chant"),
    "shatta":    (["R..R..R...R.....|L---------------", "R.....R...R.....|C..C..C........."], ["x..x..x...x.x...", "t:x.x.xx.x..."], "repete"),
    "bouyon":    (["R.R.R.R.R.R.R.R.|.C.C.C.C.C.C.C.C"], ["xxx.xxx.xxx.x.x.", "x.x.x.x.x.x.x.x."], "chant"),
    "bombaton":  (["R..R..R.R..R..R.|...C..C....C..C."], ["x..x..x...x.x...", "..x..x..x......."], "chant"),
    # latino
    "reggaeton": (["R..R..R.R..R..R.|...C..C....C..C.", "R..R..R...R.R...|L---------------"], ["x..x..x...x.x...", "..x..x..x.x....."], "chant"),
    "bailefunk": (["R..R..R...R.R...|C..C..C...C.C..."], ["x..x..x...x.x...", "xx.x..x.x.x....."], "repete"),
    "latino":    (["R..F..R.R..F..R.|1.3.2.3.4.3.2.3.", "R...F...R...F...|C..C..C...C..C.."], ["x.x.x.x.x.x.....", "..x.x.x.x.x.x..."], "ligne"),
    "bossa":     (["R..F..F.R..F..F.|C.C..C.C..C..C..", "R.....F.R.....F.|L..C..C...C..C.."], ["x.x..x.x..x.x...", "x---..x.x.x---.."], "ligne"),
    # club & électro
    "ukg":       (["R.....R...R.....|..C..C....C..C..", "R..R....R..R..A.|C..C...C..C....."], ["..x.x...x..x....", "x..x.x...x.x...."], "ligne"),
    "twostep":   (["R.....R...R.....|..C..C....C..C..", "R..R....R..R....|L-------L-------"], ["..x.x...x..x....", "x..x.x...x.x...."], "ligne"),
    "electro":   (["R.R.R.R.R.R.R.R.|1.2.3.4.1.2.3.4.", "R...R...R...R...|C.C.C.C.C.C.C.C."], ["x.x.x.x.x.x.x.x.", "x..x..x.x..x..x."], "run"),
    "electrohouse":(["R...R...R...R...|..C...C...C...C.", ".RRR.RRR.RRR.RRR|..C...C...C...C."], ["x..x..x.x..x..x.", "x.x.x...x.x.x..."], "run"),
    "techno":    (["R...R...R...R...|..k...k...k...k.", "R..RR..RR..RR..R|1..2..3..4..3..2"], ["x..x..x.x..x..x.", "x...x...x...x..."], "run"),
    "minimal":   (["R.......R.......|...k.......k....", "R...............|..1...2...3....."], ["x.......x.......", "..x.......x....."], "run"),
    "dubstep":   (["R-------R-------|L---------------", "R--.....R--..R..|L-------L-------"], ["t:x.xx.x..x...", "x...x.x.x......."], "repete"),
    "club":      (["R...R...R...R...|..C...C...C...C.", ".RRR.RRR.RRR.RRR|..C...C...C...C."], ["x..x..x.x..x..x.", "x.x.x...x.x.x..."], "run"),
    "clubenergy":(["RRRRRRRRRRRRRRRR|..C...C...C...C.", ".RRR.RRR.RRR.RRR|1.2.3.4.1.2.3.4."], ["x.x.x.x.x.x.x.x.", "x..x..x.x..x..x."], "run"),
    "edm":       (["R.R.R.R.R.R.R.R.|C.C.C.C.C.C.C.C.", ".R.R.R.R.R.R.R.R|..C...C...C...C."], ["x..x..x.x..x..x.", "x.x.x.x.x.x.x..."], "run"),
    # pop & rock
    "pop":       (["R...R...R...R...|C.C.C.C.C.C.C.C.", "R.....R.R.......|L-------C...C..."], ["x.x.x.x---x.x...", "..x.x.x.x.x.x---"], "ligne"),
    "poprock":   (["R.R.R.R.R.R.R.R.|C-C-C-C-C-C-C-C-"], ["x.x.x.x-x.x.x---", "x---x.x.x---x..."], "ligne"),
    "rock":      (["R.R.R.R.R.R.R.R.|C-C-C-C-C-C-C-C-", "R.R.R.R.R.R.F.A.|C---C---C---C---"], ["x.x.x.x-x.x.x---", "x...x.x.x.x....."], "blues"),
    "alternative":(["R.R.R.R.R.R.R.R.|1.2.3.2.1.2.3.2.", "R-------R-------|L-------L-------"], ["x---x.x.x---....", "..x.x.x.x---...."], "ligne"),
    "variete":   (["R.......F.......|1.2.3.2.1.2.3.2.", "R...F...R...F...|L---C...L---C..."], ["x.x.x.x---x.x...", "..x.x.x.x-x-x---"], "ligne"),
    "seventies": (["R..R..F.R..R..A.|..C...C...C...C.", "R.RR..R.R.RR..R.|.k.k.k.k.k.k.k.k"], ["x.x...x.x.x.x...", "..x.x.x---......"], "blues"),
    "eighties":  (["R.R.R.R.R.R.R.R.|1.2.3.4.3.2.1.2.", "RRRRRRRRRRRRRRRR|C-------C-------"], ["x.x.x.x.x.x.x---", "x---x.x.x---...."], "ligne"),
    "blues":     (["R...T...F...O...|..C...C...C...C.", "R..R..T.F..F..A.|L-----C.....C..."], ["t:x..x.xx..x..", "t:x.x..xx.x...", "x--.x.x.x---...."], "blues"),
    "citypop":   (["R..R..F.R..R..A.|C...C.C...C.C...", "R.R...F.R.R...F.|L-----C...C....."], ["x.x.x.x-x.x.....", "..x.x.x.x.x-x---"], "ligne"),
    # jazz, classique & ambiances
    "jazz":      (["R...F...O...A...|..C.....C.....C.", "R...T...F...A...|C..C...C..C....."], ["t:x.xx.xx.x..", "t:xxx.x.xx.x..", "x.x.x.x.x.x....."], "blues"),
    "classique": (["R.......F.......|1.2.3.2.1.2.3.2.", "R...........F...|1.3.2.3.4.3.2.3."], ["x.x.x.x.x---x...", "x---x.x.x.x.x---"], "ligne"),
    "lofi":      (["R-----..F-----..|L-------L-------", "R.....R.....A...|C-......C-......"], ["x.x..x.x---.....", "..x.x---x.x....."], "ligne"),
    "planante":  (["R---------------|L---------------"], ["x-------x---....", "..x-----x-------"], "ligne"),
    "triste":    (["R-------F-------|1.2.3.2.1.2.3.2.", "R---------------|L---------------"], ["x---x.x.x-------", "..x-x---x---...."], "ligne"),
    "joyeuse":   (["R...F...R...F...|.C.C.C.C.C.C.C.C"], ["x.x.x.x.x.x.x---", "x.xxx.x.x.x....."], "appel"),
    # monde
    "oriental":  (["R..R..R.R...R...|C..C..C.C...C..."], ["xxx.x.x.x.x.x...", "x.xx.x.x---x..."], "ligne"),
    "asiatique": (["R-------F-------|1...2...3...2..."], ["x---x.x.x---....", "x.x.x---x---...."], "ligne"),
    "hindoue":   (["R---------------|L---------------"], ["xxx.x.x.x.xxx...", "x.xx.x.x---x..."], "ligne"),
    "world":     (["R..R..R...F..R..|..C..C....C..C.."], ["x..x..x...x.x...", "..x.x...x..x...."], "appel"),
    "guerre":    (["R.R.RR.RR.R.RR.R|C---C---C---C---"], ["x.xxx.x.x---x...", "x---x.x.x.x....."], "ligne"),
}
def norm(x, n):
    return (x + "." * n)[:n]


def grooves():
    """-> {style: (grooves [(basse, accords)], motifs [(pas, chaine)], idiome)} avec longueurs normalisées"""
    out = {}
    for k, (gr, me, idi) in G.items():
        gg = []
        for g in gr:
            b, c = g.split("|"); n = 32 if max(len(b), len(c)) > 16 else 16
            gg.append((norm(b, n), norm(c, n)))
        mm = []
        for m in me:
            if m.startswith("t:"): mm.append((12, norm(m[2:], 12)))
            else: mm.append((16, norm(m, 16)))
        out[k] = (gg, mm, IDIOMS.index(idi))
    return out


IDIOMS = ["ligne", "arpege", "repete", "blues", "appel", "gospel", "chant", "run"]
