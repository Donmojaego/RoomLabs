#pragma once
// =============================================================================
// African Riddim — instruments.
// 0-53   : un instrument par pays (index des planches), synthèse physique / modale.
// 54-67  : instruments de synthèse ajoutés en 0.2 (vuvuzela, qraqeb, sitar, guitare, log drum, claviers, cuivres…).
// 68-80  : instruments échantillonnés de la banque CC0 intégrée (Versilian Community Sample Library).
// 81-105 : instruments échantillonnés de la banque de test (samples fournis par DonMoja, installée à part).
// Ce sont des interprétations sonores : plusieurs de ces instruments existent dans plusieurs pays
// et aucune correspondance n'est présentée comme exclusive.
// L'ordre est FIGÉ (paramètre « instrument » des sessions) : on ajoute toujours à la fin.
// =============================================================================
namespace afr
{
enum class Model { Pluck, Lamella, Bar, Drum, Wind, Bow, MouthBow, Sample, Keys, Synth };
enum class Cat { Cordes, Percussions, Lamellophones, Vents, Claviers };

struct Inst
{
    const char* id; const char* country; const char* name; Cat cat; Model model;
    int octave;          // décalage d'octave pour que le do central sonne dans le bon registre
    float decay;         // secondes (T60 approx. au do central)
    float bright;        // 0..1 : éclat de l'excitation / perte des aigus
    float buzz;          // 0..1 : grésillement (chevalet, membrane de mirliton, anneaux de la sanza)
    float body;          // fréquence de la résonance de caisse (Hz)
    float bodyQ, bodyGain;
    float pos;           // position d'attaque (cordes) ou mélange des modes
    float detune;        // cents : 2e corde / 2e tuyau
    float special;       // usage selon le modèle (glissé du tambour parlant, bourdon de la cornemuse…)
    const char* sample = nullptr;   // Model::Sample : clé de l'instrument dans les banques (.afrb)
};

// id, pays, instrument, catégorie, modèle, octave, decay, bright, buzz, body, Q, gain, pos, detune, special
inline constexpr int kNumInst = 122;
inline constexpr Inst kInst[kNumInst] = {
 { "ma", "Maroc", "Guembri", Cat::Cordes, Model::Pluck, -2, 1.4f, .35f, .55f, 110, 1.2f, .9f, .18f, 0, 0 },
 { "dz", "Algérie", "Gasba", Cat::Vents, Model::Wind, 0, 0, .25f, 0, 900, 1.5f, .5f, .9f, 0, 0 },
 { "tn", "Tunisie", "Mezoued", Cat::Vents, Model::Wind, 0, 0, .8f, .2f, 1400, 2, .6f, .1f, 6, 1 },
 { "ly", "Libye", "Zummara", Cat::Vents, Model::Wind, 0, 0, .7f, .1f, 1100, 2, .5f, .15f, 9, 0 },
 { "eg", "Égypte", "Oud", Cat::Cordes, Model::Pluck, -1, 2.2f, .45f, .05f, 160, 1.4f, .8f, .14f, 4, 0 },
 { "sd", "Soudan", "Tanbura", Cat::Cordes, Model::Pluck, -1, 2.4f, .55f, .6f, 140, 1.2f, .8f, .1f, 0, 0 },
 { "mr", "Mauritanie", "Ardin", Cat::Cordes, Model::Pluck, 0, 3.0f, .6f, .15f, 220, 1.3f, .6f, .3f, 0, 0 },
 { "ml", "Mali", "Ngoni", Cat::Cordes, Model::Pluck, 0, 1.6f, .6f, .35f, 260, 1.5f, .7f, .12f, 0, 0 },
 { "sn", "Sénégal", "Sabar", Cat::Percussions, Model::Drum, 0, .5f, .8f, 0, 0, 0, 0, .45f, 0, 0 },
 { "gm", "Gambie", "Kora", Cat::Cordes, Model::Pluck, 0, 3.2f, .65f, .25f, 180, 1.2f, .8f, .2f, 0, 0 },
 { "gn", "Guinée", "Balafon", Cat::Percussions, Model::Bar, 0, .9f, .7f, .55f, 0, 0, 0, .5f, 0, 0 },
 { "gw", "Guinée-Bissau", "Tina", Cat::Percussions, Model::Drum, -1, .6f, .3f, 0, 0, 0, 0, .3f, 0, 3 },
 { "sl", "Sierra Leone", "Kondi", Cat::Lamellophones, Model::Lamella, 0, 1.8f, .55f, .35f, 330, 2, .5f, .5f, 0, 0 },
 { "lr", "Liberia", "Gbi", Cat::Percussions, Model::Bar, -1, .45f, .4f, 0, 0, 0, 0, .2f, 0, 1 },
 { "ci", "Côte d’Ivoire", "Attoungblan", Cat::Percussions, Model::Drum, 0, .5f, .6f, 0, 0, 0, 0, .5f, 0, 1 },
 { "bf", "Burkina Faso", "Bendré", Cat::Percussions, Model::Drum, -1, .8f, .35f, .4f, 0, 0, 0, .4f, 0, 2 },
 { "gh", "Ghana", "Seperewa", Cat::Cordes, Model::Pluck, 0, 2.6f, .6f, .1f, 240, 1.3f, .7f, .2f, 0, 0 },
 { "tg", "Togo", "Kologo", Cat::Cordes, Model::Pluck, -1, 1.2f, .5f, .45f, 200, 1.4f, .8f, .12f, 0, 0 },
 { "bj", "Bénin", "Agogo", Cat::Percussions, Model::Bar, 0, 1.4f, .9f, 0, 0, 0, 0, .8f, 0, 2 },
 { "ne", "Niger", "Goge", Cat::Cordes, Model::Bow, 0, 0, .55f, .3f, 500, 2, .7f, 0, 7, 0 },
 { "ng", "Nigeria", "Dùndún", Cat::Percussions, Model::Drum, 0, .55f, .6f, .1f, 0, 0, 0, .5f, 0, 1 },
 { "td", "Tchad", "Kakaki", Cat::Vents, Model::Wind, -1, 0, .9f, .3f, 700, 1.5f, .7f, .0f, 4, 2 },
 { "cm", "Cameroun", "Mvet", Cat::Cordes, Model::Pluck, 0, 2.0f, .5f, .5f, 200, 1.3f, .8f, .22f, 0, 0 },
 { "cf", "Centrafrique", "Sanza", Cat::Lamellophones, Model::Lamella, 0, 1.5f, .5f, .55f, 280, 2, .6f, .45f, 0, 0 },
 { "cg", "République du Congo", "Ngoma", Cat::Percussions, Model::Drum, -1, .45f, .55f, 0, 0, 0, 0, .55f, 0, 0 },
 { "cd", "RDC", "Likembe", Cat::Lamellophones, Model::Lamella, 0, 1.9f, .6f, .65f, 300, 2, .6f, .5f, 0, 0 },
 { "ga", "Gabon", "Ngombi", Cat::Cordes, Model::Pluck, 0, 2.8f, .55f, .1f, 230, 1.3f, .7f, .25f, 0, 0 },
 { "gq", "Guinée équatoriale", "Mvet", Cat::Cordes, Model::Pluck, 0, 2.2f, .45f, .45f, 180, 1.3f, .8f, .25f, 3, 0 },
 { "st", "São Tomé-et-Príncipe", "Puita", Cat::Percussions, Model::Drum, -1, .5f, .4f, .2f, 0, 0, 0, .3f, 0, 4 },
 { "ao", "Angola", "Kissanje", Cat::Lamellophones, Model::Lamella, 0, 2.2f, .65f, .3f, 320, 2, .5f, .55f, 0, 0 },
 { "cv", "Cabo Verde", "Cavaquinho", Cat::Cordes, Model::Pluck, 1, 1.6f, .85f, 0, 400, 1.4f, .6f, .16f, 6, 0 },
 { "km", "Comores", "Gabusi", Cat::Cordes, Model::Pluck, 0, 1.6f, .5f, .2f, 230, 1.5f, .8f, .2f, 3, 0 },
 { "mg", "Madagascar", "Valiha", Cat::Cordes, Model::Pluck, 1, 3.4f, .8f, .1f, 600, 1.2f, .5f, .2f, 0, 0 },
 { "mu", "Maurice", "Ravanne", Cat::Percussions, Model::Drum, -1, .4f, .55f, .3f, 0, 0, 0, .6f, 0, 5 },
 { "sc", "Seychelles", "Moutya", Cat::Percussions, Model::Drum, -1, .6f, .35f, .2f, 0, 0, 0, .4f, 0, 5 },
 { "mz", "Mozambique", "Timbila", Cat::Percussions, Model::Bar, 0, 1.0f, .6f, .6f, 0, 0, 0, .45f, 0, 0 },
 { "mw", "Malawi", "Bangwe", Cat::Cordes, Model::Pluck, 0, 2.6f, .7f, .35f, 300, 1.3f, .6f, .22f, 0, 0 },
 { "zm", "Zambie", "Silimba", Cat::Percussions, Model::Bar, 0, 1.1f, .65f, .5f, 0, 0, 0, .5f, 0, 0 },
 { "zw", "Zimbabwe", "Mbira", Cat::Lamellophones, Model::Lamella, 0, 2.6f, .6f, .5f, 260, 2, .6f, .5f, 0, 0 },
 { "bw", "Botswana", "Segaba", Cat::Cordes, Model::Bow, -1, 0, .45f, .2f, 400, 2, .8f, 0, 0, 0 },
 { "na", "Namibie", "!Gais-tsab", Cat::Cordes, Model::MouthBow, -1, 2.2f, .5f, .1f, 0, 0, 0, .3f, 0, 0 },
 { "za", "Afrique du Sud", "Uhadi", Cat::Cordes, Model::MouthBow, -1, 2.6f, .45f, .05f, 0, 0, 0, .4f, 0, 1 },
 { "ls", "Lesotho", "Lesiba", Cat::Vents, Model::Wind, 0, 0, .75f, .5f, 900, 3, .7f, .3f, 0, 3 },
 { "sz", "Eswatini", "Makhweyane", Cat::Cordes, Model::MouthBow, -1, 2.4f, .5f, .1f, 0, 0, 0, .35f, 0, 1 },
 { "bi", "Burundi", "Inanga", Cat::Cordes, Model::Pluck, -1, 2.6f, .4f, .3f, 150, 1.2f, .8f, .3f, 0, 0 },
 { "rw", "Rwanda", "Inanga", Cat::Cordes, Model::Pluck, -1, 2.8f, .45f, .25f, 160, 1.2f, .8f, .28f, 0, 0 },
 { "ug", "Ouganda", "Adungu", Cat::Cordes, Model::Pluck, 0, 2.4f, .5f, .1f, 200, 1.3f, .7f, .2f, 0, 0 },
 { "ke", "Kenya", "Nyatiti", Cat::Cordes, Model::Pluck, -1, 2.4f, .6f, .55f, 170, 1.3f, .8f, .15f, 0, 0 },
 { "tz", "Tanzanie", "Zeze", Cat::Cordes, Model::Pluck, 0, 1.4f, .6f, .4f, 280, 1.6f, .8f, .15f, 0, 0 },
 { "et", "Éthiopie", "Krar", Cat::Cordes, Model::Pluck, 0, 2.2f, .7f, .2f, 260, 1.3f, .6f, .18f, 0, 0 },
 { "er", "Érythrée", "Krar", Cat::Cordes, Model::Pluck, 0, 2.0f, .65f, .3f, 240, 1.3f, .6f, .2f, 0, 0 },
 { "dj", "Djibouti", "Kaban", Cat::Cordes, Model::Pluck, -1, 1.9f, .5f, .05f, 170, 1.4f, .8f, .14f, 5, 0 },
 { "so", "Somalie", "Kaban", Cat::Cordes, Model::Pluck, -1, 2.1f, .55f, .05f, 180, 1.4f, .8f, .16f, 4, 0 },
 { "ss", "Soudan du Sud", "Adungu", Cat::Cordes, Model::Pluck, 0, 2.6f, .5f, .15f, 210, 1.3f, .7f, .22f, 0, 0 },
 // ---- 0.2 : synthèse
 { "vuvu", "Afrique du Sud", "Vuvuzela", Cat::Vents, Model::Wind, -1, 0, .9f, .4f, 650, 1.5f, .7f, .1f, 0, 4 },
 { "qraqeb", "Maroc", "Qraqeb", Cat::Percussions, Model::Bar, 1, .28f, .95f, 0, 0, 0, 0, .5f, 0, 3 },
 { "sitar", "Fusion orientale", "Sitar", Cat::Cordes, Model::Pluck, 0, 3.2f, .75f, .85f, 320, 1.5f, .5f, .08f, 7, 0 },
 { "nyanga", "Mozambique", "Flûte de Pan (nyanga)", Cat::Vents, Model::Wind, 0, 0, .35f, 0, 1100, 1.5f, .5f, .9f, 0, 5 },
 { "gtr_el", "Afrique centrale et de l’Ouest", "Guitare électrique claire", Cat::Cordes, Model::Pluck, 0, 2.6f, .85f, 0, 2200, .9f, .3f, .12f, 6, 1 },
 { "logdrum", "Afrique du Sud", "Log drum amapiano", Cat::Percussions, Model::Drum, -1, .9f, .3f, 0, 0, 0, 0, .15f, 0, 6 },
 { "piano_cd", "Côte d’Ivoire", "Piano synthé coupé-décalé", Cat::Claviers, Model::Keys, 0, 1.8f, .75f, 0, 0, 0, 0, 0, 0, 0 },
 { "orgue", "Nigeria", "Orgue afrobeat", Cat::Claviers, Model::Keys, 0, 0, .6f, .3f, 0, 0, 0, 0, 0, 1 },
 { "lead", "Fusion", "Synthé lead", Cat::Claviers, Model::Synth, 0, 0, .7f, 0, 0, 0, 0, 0, 12, 0 },
 { "brass_syn", "Fusion", "Cuivres synthé", Cat::Vents, Model::Synth, 0, 0, .6f, 0, 0, 0, 0, 0, 8, 1 },
 { "bass_syn", "Fusion", "Basse synthé", Cat::Claviers, Model::Synth, -1, 0, .4f, 0, 0, 0, 0, 0, 0, 2 },
 { "bass_el", "Afrique centrale", "Basse électrique", Cat::Cordes, Model::Pluck, -2, 2.2f, .3f, 0, 110, 1.f, .5f, .22f, 0, 0 },
 { "djembe_syn", "Afrique de l’Ouest", "Djembé", Cat::Percussions, Model::Drum, 0, .45f, .85f, 0, 0, 0, 0, .7f, 0, 0 },
 { "trumpet_syn", "Afrique de l’Ouest et de l’Est", "Trompette", Cat::Vents, Model::Wind, 0, 0, .85f, 0, 1300, 1.5f, .6f, .1f, 0, 6 },
 // ---- 0.2 : banque CC0 intégrée (VCSL)
 { "kal_ke", "Kenya", "Kalimba (échantillons)", Cat::Lamellophones, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "kal_ke" },
 { "kal_tz", "Tanzanie", "Ilimba / kalimba (échantillons)", Cat::Lamellophones, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "kal_tz" },
 { "mbira_s", "Zimbabwe", "Mbira dzaVadzimu (échantillons)", Cat::Lamellophones, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "mbira_s" },
 { "nyunga", "Mozambique", "Nyunga nyunga (échantillons)", Cat::Lamellophones, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "nyunga" },
 { "balafon_s", "Afrique de l’Ouest", "Balafon (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "balafon_s" },
 { "agogo_s", "Afrique de l’Ouest", "Agogo (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "agogo_s" },
 { "slit", "Afrique centrale et de l’Ouest", "Tambour à fente (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "slit" },
 { "darbuka_s", "Maghreb et Égypte", "Darbouka (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "darbuka_s" },
 { "bendir_s", "Maghreb", "Bendir (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "bendir_s" },
 { "conga_s", "Fusion", "Congas et bongos (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "conga_s" },
 { "sax_s", "Nigeria, Kenya, Cameroun", "Saxophone ténor (échantillons)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "sax_s" },
 { "marimba_s", "Afrique australe", "Marimba (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "marimba_s" },
 { "shaker_s", "Afrique", "Shakers et cabasa (échantillons)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "shaker_s" },
 // ---- 0.2 : banque de test (ZIP DonMoja)
 { "xylo_t", "Afrique de l’Ouest", "Xylophone (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "xylo_t" },
 { "gtr_ac_t", "Afrique", "Guitare acoustique (test)", Cat::Cordes, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "gtr_ac_t" },
 { "uke_t", "Cabo Verde", "Ukulélé, accords (test)", Cat::Cordes, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "uke_t" },
 { "djembe_t", "Afrique de l’Ouest", "Djembé (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "djembe_t" },
 { "udu_t", "Nigeria", "Udu (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "udu_t" },
 { "dundun_t", "Afrique de l’Ouest", "Dùndún et bougarabou (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dundun_t" },
 { "sabar_t", "Sénégal", "Sabar (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "sabar_t" },
 { "conga_t", "Afrique centrale", "Congas, bongos, cajón (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "conga_t" },
 { "cloches_t", "Afrique de l’Ouest", "Agogo et cloches (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "cloches_t" },
 { "shaker_t", "Afrique", "Shakers et maracas (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "shaker_t" },
 { "logdrum_t", "Afrique du Sud", "Log drum DonMoja (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "logdrum_t" },
 { "logdrum2_t", "Afrique du Sud", "Log drum amapiano 2 (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "logdrum2_t" },
 { "marimba_t", "Afrique australe", "Marimba (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "marimba_t" },
 { "kalimba_t", "Afrique australe et de l’Est", "Kalimba (test)", Cat::Lamellophones, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "kalimba_t" },
 { "sax_t", "Nigeria, Kenya", "Saxophone (test)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "sax_t" },
 { "trumpet_t", "Nigeria, Kenya, Ghana", "Trompette (test)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "trumpet_t" },
 { "flute_t", "Afrique de l’Ouest", "Flûte (test)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "flute_t" },
 { "epiano_t", "Fusion", "Piano électrique (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "epiano_t" },
 { "maghreb_t", "Maghreb", "Percussions du Maghreb (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "maghreb_t" },
 { "tabla_t", "Fusion orientale", "Tabla (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "tabla_t" },
 { "b808_t", "Fusion", "Basse 808 (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "b808_t" },
 { "synth_t", "Fusion", "Synthé, one-shots (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "synth_t" },
 { "steel_t", "Fusion", "Steel drum (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "steel_t" },
 { "percu_t", "Fusion", "Petites percussions (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "percu_t" },
 { "keys_t", "Fusion", "Accords de claviers (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "keys_t" },
 { "ama_kit_t", "Afrique du Sud", "Kit amapiano DonMoja (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "ama_kit_t" },
 { "ama_perc_t", "Afrique du Sud", "Percussions amapiano DonMoja (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "ama_perc_t" },
 { "ama_log_t", "Afrique du Sud", "Log drum Sliz (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "ama_log_t" },
 { "dm_saw_t", "Fusion", "Synthé saw DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_saw_t" },
 { "dm_strings_t", "Fusion", "Cordes saw DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_strings_t" },
 { "dm_mood_t", "Fusion", "Synthé mood DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_mood_t" },
 { "dm_pad_t", "Fusion", "Nappe ambiance DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_pad_t" },
 { "dm_stab_t", "Afrique du Sud", "Stab synthé amapiano (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_stab_t" },
 { "dm_sub_t", "Afrique du Sud", "Basse sub DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_sub_t" },
 { "dm_growl_t", "Fusion", "Basse growl DonMoja (test)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_growl_t" },
 { "dm_vox_t", "RDC", "Voix et sifflets DonMoja (test)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_vox_t" },
 { "dm_main_t", "Afrique centrale", "Bongos, claves, maracas DonMoja (test)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "dm_main_t" },
 { "kit_arab", "Moyen-Orient", "Kit batterie arab (à retirer)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "kit_arab" },
 { "perc_arab", "Moyen-Orient", "Percussions arab (à retirer)", Cat::Percussions, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "perc_arab" },
 { "vox_arab", "Moyen-Orient", "Voix et effets arab (à retirer)", Cat::Vents, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "vox_arab" },
 { "b808_arab", "Moyen-Orient", "Basse 808 arab (à retirer)", Cat::Claviers, Model::Sample, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "b808_arab" },
};
inline const char* catName (Cat c) { switch (c) { case Cat::Cordes: return "Cordes"; case Cat::Percussions: return "Percussions"; case Cat::Lamellophones: return "Lamellophones"; case Cat::Claviers: return "Claviers"; default: return "Vents"; } }
} // namespace afr
