# African Riddim 0.2 — rapport de mise à jour

## Résumé

- 54 pays × 3 villes = 162 villes sélectionnables (carte : pays → ville → instruments).
- 106 instruments : 54 d'origine + 14 nouveaux en synthèse + 13 échantillonnés CC0 (intégrés) + 25 de la banque de test (ZIP).
- Tous les pays ont au moins 5 instruments distincts jouables **sans** la banque de test, et au moins 1 instrument par ville.
- Sortie générale −2,5 dB après mixage et effets (mesurée : −2,50 dB, appliquée une seule fois ; le vu-mètre lit le niveau final).
- Carte : plus aucun nom au repos ; à la sélection, nom du pays + points des villes + nom de la ville choisie ; les anciens noms sont retirés ; un clic hors de la carte ferme la sélection.
- Banque Fusion (bouton FUSION) : sitar, synthés, steel drum, tabla, accords de claviers…
- Identifiants stables : les nouveaux instruments sont ajoutés à la fin (index 54 à 105) ; les projets 0.1 retrouvent leurs instruments.

## Tableau par pays

Instruments comptés une seule fois par famille (ex. balafon de synthèse + balafon échantillonné = 1). « Test » = demande la banque de test.

| Pays | Villes (instruments liés) | Instruments distincts (sans / avec banque test) | Presets créés depuis le ZIP |
|---|---|---|---|
| Maroc | Essaouira (Guembri, Qraqeb); Marrakech (Darbouka (échantillons), Bendir (échantillons), Percussions du Maghreb (test)); Fès (Oud, Gasba) | 7 / 7 | Percussions du Maghreb (test) |
| Algérie | Alger (Oud, Darbouka (échantillons)); Oran (Gasba, Synthé lead, Percussions du Maghreb (test)); Tamanrasset (Goge, Bendir (échantillons)) | 7 / 7 | Percussions du Maghreb (test) |
| Tunisie | Tunis (Mezoued, Darbouka (échantillons)); Sfax (Oud, Bendir (échantillons)); Kairouan (Gasba, Percussions du Maghreb (test)) | 7 / 7 | Percussions du Maghreb (test) |
| Libye | Tripoli (Zummara, Darbouka (échantillons)); Benghazi (Oud, Percussions du Maghreb (test)); Ghadamès (Bendir (échantillons), Goge) | 6 / 6 | Percussions du Maghreb (test) |
| Égypte | Le Caire (Oud, Darbouka (échantillons), Synthé lead); Alexandrie (Zummara, Percussions du Maghreb (test)); Assouan (Tanbura, Bendir (échantillons)) | 7 / 7 | Percussions du Maghreb (test) |
| Soudan | Khartoum (Tanbura, Darbouka (échantillons)); Port-Soudan (Oud, Bendir (échantillons)); El Obeid (Kakaki, Shakers et cabasa (échantillons)) | 7 / 7 | — |
| Mauritanie | Nouakchott (Ardin, Ngoni); Nouadhibou (Bendir (échantillons), Djembé); Atar (Shakers et cabasa (échantillons), Goge) | 6 / 6 | Djembé (test) |
| Mali | Bamako (Ngoni, Kora, Djembé, Djembé (test)); Ségou (Balafon, Balafon (échantillons)); Tombouctou (Goge, Guitare électrique claire) | 7 / 8 | Djembé (test), Flûte (test), Shakers et maracas (test), Xylophone (test) |
| Sénégal | Dakar (Sabar, Sabar (test), Synthé lead); Saint-Louis (Kora, Ngoni); Ziguinchor (Djembé, Balafon) | 8 / 8 | Djembé (test), Sabar (test) |
| Gambie | Banjul (Kora, Djembé); Serekunda (Sabar, Synthé lead); Janjanbureh (Ngoni, Balafon) | 6 / 6 | Sabar (test) |
| Guinée | Conakry (Balafon, Djembé, Guitare électrique claire); Kankan (Kora, Balafon (échantillons)); Nzérékoré (Kondi, Tambour à fente (échantillons)) | 6 / 7 | Djembé (test), Flûte (test), Xylophone (test) |
| Guinée-Bissau | Bissau (Tina, Guitare électrique claire, Basse électrique); Bafatá (Kora, Djembé); Gabú (Balafon, Shakers et cabasa (échantillons)) | 7 / 7 | — |
| Sierra Leone | Freetown (Kondi, Guitare électrique claire); Bo (Tambour à fente (échantillons), Gbi); Kenema (Balafon, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Liberia | Monrovia (Gbi, Guitare électrique claire); Gbarnga (Kondi, Shakers et cabasa (échantillons)); Buchanan (Djembé, Balafon) | 6 / 6 | — |
| Côte d’Ivoire | Abidjan (Piano synthé coupé-décalé, Synthé lead, Basse synthé); Bouaké (Attoungblan, Djembé); Yamoussoukro (Balafon, Shakers et cabasa (échantillons)) | 8 / 9 | Basse 808 (test), Djembé (test), Piano électrique (test) |
| Burkina Faso | Ouagadougou (Bendré, Djembé); Bobo-Dioulasso (Balafon, Balafon (échantillons), Ngoni); Koudougou (Kologo, Shakers et cabasa (échantillons)) | 6 / 6 | Djembé (test), Xylophone (test) |
| Ghana | Accra (Guitare électrique claire, Cuivres synthé, Trompette); Kumasi (Seperewa, Dùndún); Tamale (Kologo, Balafon) | 10 / 10 | Agogo et cloches (test), Dùndún et bougarabou (test), Trompette (test) |
| Togo | Lomé (Agogo, Agogo (échantillons), Guitare électrique claire); Kara (Kologo, Djembé); Sokodé (Dùndún, Shakers et cabasa (échantillons)) | 6 / 6 | Agogo et cloches (test), Dùndún et bougarabou (test) |
| Bénin | Cotonou (Agogo, Cuivres synthé, Guitare électrique claire); Porto-Novo (Dùndún, Congas et bongos (échantillons)); Ouidah (Udu (test), Shakers et cabasa (échantillons), Agogo (échantillons)) | 6 / 7 | Agogo et cloches (test), Dùndún et bougarabou (test), Udu (test) |
| Niger | Niamey (Goge, Ngoni); Zinder (Kakaki, Dùndún); Agadez (Guitare électrique claire, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Nigeria | Lagos (Saxophone ténor (échantillons), Trompette, Orgue afrobeat, Guitare électrique claire, Dùndún); Kano (Kakaki, Goge); Port Harcourt (Udu (test), Tambour à fente (échantillons)) | 13 / 15 | Agogo et cloches (test), Dùndún et bougarabou (test), Piano électrique (test), Saxophone (test), Trompette (test), Udu (test) |
| Tchad | N’Djamena (Kakaki, Dùndún); Moundou (Balafon, Djembé); Abéché (Goge, Bendir (échantillons)) | 6 / 6 | — |
| Cameroun | Yaoundé (Mvet, Balafon); Douala (Guitare électrique claire, Basse électrique, Saxophone ténor (échantillons)); Bamenda (Sanza, Ngoma) | 8 / 8 | Saxophone (test) |
| République centrafricaine | Bangui (Sanza, Guitare électrique claire); Berbérati (Ngoma, Shakers et cabasa (échantillons)); Bambari (Balafon, Tambour à fente (échantillons)) | 6 / 6 | — |
| République du Congo | Brazzaville (Guitare électrique claire, Basse électrique, Ngoma); Pointe-Noire (Likembe, Congas et bongos (échantillons)); Dolisie (Ngombi, Shakers et cabasa (échantillons)) | 7 / 7 | Congas, bongos, cajón (test) |
| République démocratique du Congo | Kinshasa (Guitare électrique claire, Basse électrique, Synthé lead); Lubumbashi (Likembe, Guitare acoustique (test), Shakers et cabasa (échantillons)); Kisangani (Ngoma, Tambour à fente (échantillons)) | 8 / 9 | Congas, bongos, cajón (test), Guitare acoustique (test) |
| Gabon | Libreville (Ngombi, Guitare électrique claire); Port-Gentil (Ngoma, Shakers et cabasa (échantillons)); Franceville (Mvet, Tambour à fente (échantillons)) | 6 / 6 | — |
| Guinée équatoriale | Malabo (Guitare électrique claire, Basse électrique); Bata (Mvet, Ngoma); Ebebiyín (Balafon, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| São Tomé-et-Príncipe | São Tomé (Puita, Guitare électrique claire); Santo António (Shakers et cabasa (échantillons), Congas et bongos (échantillons)); Neves (Cavaquinho, Basse électrique) | 6 / 6 | — |
| Angola | Luanda (Kissanje, Guitare électrique claire, Basse électrique); Benguela (Congas et bongos (échantillons), Shakers et cabasa (échantillons)); Huambo (Marimba (échantillons), Tambour à fente (échantillons)) | 7 / 7 | Congas, bongos, cajón (test) |
| Cabo Verde | Praia (Cavaquinho, Basse électrique, Shakers et cabasa (échantillons)); Mindelo (Guitare électrique claire, Ukulélé, accords (test), Guitare acoustique (test)); Assomada (Congas et bongos (échantillons), Petites percussions (test)) | 5 / 8 | Guitare acoustique (test), Petites percussions (test), Shakers et maracas (test), Ukulélé, accords (test) |
| Comores | Moroni (Gabusi, Darbouka (échantillons)); Mutsamudu (Oud, Bendir (échantillons)); Fomboni (Shakers et cabasa (échantillons), Congas et bongos (échantillons)) | 6 / 6 | — |
| Madagascar | Antananarivo (Valiha, Guitare électrique claire); Toamasina (Shakers et cabasa (échantillons), Congas et bongos (échantillons)); Toliara (Basse électrique, Synthé lead) | 6 / 7 | Guitare acoustique (test) |
| Maurice | Port-Louis (Ravanne, Guitare électrique claire); Curepipe (Shakers et cabasa (échantillons), Synthé lead); Mahébourg (Basse électrique, Petites percussions (test)) | 6 / 8 | Petites percussions (test), Tabla (test) |
| Seychelles | Victoria (Moutya, Guitare électrique claire); Praslin (Ravanne, Shakers et cabasa (échantillons)); La Digue (Basse électrique, Congas et bongos (échantillons)) | 6 / 7 | Steel drum (test) |
| Mozambique | Maputo (Guitare électrique claire, Basse électrique); Beira (Nyunga nyunga (échantillons), Flûte de Pan (nyanga)); Zavala (Timbila, Marimba (échantillons)) | 7 / 7 | Marimba (test) |
| Malawi | Lilongwe (Bangwe, Guitare électrique claire); Blantyre (Ilimba / kalimba (échantillons), Basse électrique); Mzuzu (Ngoma, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Zambie | Lusaka (Guitare électrique claire, Basse électrique); Ndola (Silimba, Ilimba / kalimba (échantillons)); Livingstone (Ngoma, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Zimbabwe | Harare (Mbira, Mbira dzaVadzimu (échantillons)); Bulawayo (Marimba (échantillons), Marimba (test)); Mutare (Guitare électrique claire, Basse électrique) | 6 / 7 | Kalimba (test), Marimba (test) |
| Botswana | Gaborone (Segaba, Guitare électrique claire); Francistown (Shakers et cabasa (échantillons), Ngoma); Maun (!Gais-tsab, Basse électrique) | 6 / 6 | — |
| Namibie | Windhoek (Guitare électrique claire, Basse électrique); Swakopmund (Shakers et cabasa (échantillons), Ngoma); Rundu (!Gais-tsab, Ilimba / kalimba (échantillons)) | 6 / 6 | — |
| Afrique du Sud | Johannesburg (Soweto) (Log drum amapiano, Log drum DonMoja (test), Log drum amapiano 2 (test), Piano synthé coupé-décalé, Piano électrique (test)); Durban (Uhadi, Vuvuzela); Le Cap (Guitare électrique claire, Saxophone ténor (échantillons)) | 9 / 10 | Basse 808 (test), Log drum DonMoja (test), Log drum amapiano 2 (test), Piano électrique (test) |
| Lesotho | Maseru (Lesiba, Guitare électrique claire); Teyateyaneng (Makhweyane, Basse électrique); Mafeteng (Ngoma, Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Eswatini | Mbabane (Makhweyane, Guitare électrique claire); Manzini (Ngoma, Shakers et cabasa (échantillons)); Lobamba (Uhadi, Basse électrique) | 6 / 6 | — |
| Burundi | Gitega (Inanga, Ngoma); Bujumbura (Guitare électrique claire, Basse électrique); Ngozi (Ilimba / kalimba (échantillons), Shakers et cabasa (échantillons)) | 6 / 6 | — |
| Rwanda | Kigali (Inanga, Guitare électrique claire, Basse électrique); Huye (Ngoma, Congas et bongos (échantillons)); Musanze (Ilimba / kalimba (échantillons), Shakers et cabasa (échantillons)) | 7 / 7 | — |
| Ouganda | Kampala (Adungu, Guitare électrique claire, Basse électrique); Gulu (Kalimba (échantillons), Adungu); Jinja (Ngoma, Balafon (échantillons)) | 6 / 6 | — |
| Kenya | Nairobi (Saxophone ténor (échantillons), Trompette, Guitare électrique claire, Saxophone (test), Trompette (test)); Mombasa (Oud, Darbouka (échantillons)); Kisumu (Nyatiti, Kalimba (échantillons), Basse électrique) | 10 / 10 | Kalimba (test), Saxophone (test), Trompette (test) |
| Tanzanie | Dar es Salaam (Guitare électrique claire, Basse électrique, Cuivres synthé); Zanzibar (Oud, Darbouka (échantillons)); Dodoma (Zeze, Ilimba / kalimba (échantillons)) | 7 / 7 | Kalimba (test) |
| Éthiopie | Addis-Abeba (Krar, Saxophone ténor (échantillons), Orgue afrobeat); Gondar (Goge, Gasba); Harar (Ngoma, Darbouka (échantillons)) | 8 / 8 | — |
| Érythrée | Asmara (Krar, Guitare électrique claire); Massaoua (Oud, Darbouka (échantillons)); Keren (Ngoma, Goge) | 6 / 6 | — |
| Djibouti | Djibouti (Kaban, Guitare électrique claire); Tadjourah (Darbouka (échantillons), Shakers et cabasa (échantillons)); Ali Sabieh (Oud, Synthé lead) | 6 / 6 | — |
| Somalie | Mogadiscio (Kaban, Synthé lead, Orgue afrobeat); Hargeisa (Guitare électrique claire, Darbouka (échantillons)); Kismaayo (Ngoma, Shakers et cabasa (échantillons)) | 8 / 8 | — |
| Soudan du Sud | Djouba (Adungu, Guitare électrique claire); Wau (Ngoma, Shakers et cabasa (échantillons)); Malakal (Tanbura, Basse électrique) | 6 / 6 | — |

Aucun pays sous le minimum (3 villes, 5 instruments).

## Demandes particulières

| Demande | Réalisé | Reste à faire |
|---|---|---|
| RDC / Congo : guitare électrique de rumba | « Guitare électrique claire » (synthèse, son clair, attaque nette, chorus léger), basse électrique | Style « d'ébène » : aucun sample identifiable dans le ZIP — à préciser (référence, ou enregistrement) |
| Maroc : guembri + qraqeb (Gnawa) | Guembri (synthèse), Qraqeb (synthèse métallique), darbouka et bendir CC0, percussions du Maghreb (test) | Vrais qraqeb enregistrés recommandés |
| Afrique du Sud : vuvuzela, log drum amapiano | Vuvuzela (synthèse, jouable), Log drum amapiano accordé (synthèse) + log drums DonMoja et SLIZ (test) | — |
| Côte d'Ivoire : piano synthé coupé-décalé | Piano synthé FM coupé-décalé, synthé lead, basse synthé, piano électrique (test) | Écoute sur un motif coupé-décalé à faire dans FL Studio |
| Nigeria / Kenya : saxophones, trompettes, afrobeat | Saxophone ténor CC0 (16 notes), saxophone et trompette (test), trompette et cuivres synthé, orgue afrobeat | Trompette : pas de multisample libre trouvé, la trompette de synthèse sert de base |
| Udu, djembé, flûte de Pan, kora, xylophone, marimba, balafon, guitares, sitar | Udu (test), djembé (synthèse + test), nyanga/flûte de Pan (synthèse), kora, xylophone (test, 33 notes), marimba (CC0 + test), balafon (synthèse + CC0), guitares, sitar (synthèse, Fusion) | — |
| Boucles et phrases synchronisées | Le moteur ne gère pas encore la synchro au tempo : les phrases de claviers sont jouables en déclenchement (« Accords de claviers (test) ») | Synchro au tempo : prochaine version |

## Banques et licences

| Instrument | Banque | Sons / zones | Licence / statut |
|---|---|---|---|
| Kalimba (échantillons) | CC0 intégrée | 9 / 9 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Ilimba / kalimba (échantillons) | CC0 intégrée | 16 / 16 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Mbira dzaVadzimu (échantillons) | CC0 intégrée | 16 / 16 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Nyunga nyunga (échantillons) | CC0 intégrée | 14 / 14 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Balafon (échantillons) | CC0 intégrée | 7 / 16 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Agogo (échantillons) | CC0 intégrée | 2 / 36 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Tambour à fente (échantillons) | CC0 intégrée | 2 / 36 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Darbouka (échantillons) | CC0 intégrée | 5 / 90 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Bendir (échantillons) | CC0 intégrée | 6 / 90 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Congas et bongos (échantillons) | CC0 intégrée | 10 / 148 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Saxophone ténor (échantillons) | CC0 intégrée | 16 / 16 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Marimba (échantillons) | CC0 intégrée | 10 / 10 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Shakers et cabasa (échantillons) | CC0 intégrée | 9 / 77 | CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL |
| Xylophone (test) | test (hors dépôt) | 16 / 16 | soundpacks.com (packs gratuits) — redistribution dans un plugin à confirmer |
| Guitare acoustique (test) | test (hors dépôt) | 12 / 12 | soundpacks.com (packs gratuits) — redistribution dans un plugin à confirmer |
| Ukulélé, accords (test) | test (hors dépôt) | 20 / 85 | soundpacks.com (packs gratuits) — redistribution dans un plugin à confirmer |
| Djembé (test) | test (hors dépôt) | 3 / 27 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Udu (test) | test (hors dépôt) | 4 / 36 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Dùndún et bougarabou (test) | test (hors dépôt) | 5 / 45 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Sabar (test) | test (hors dépôt) | 4 / 36 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Congas, bongos, cajón (test) | test (hors dépôt) | 12 / 84 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Agogo et cloches (test) | test (hors dépôt) | 8 / 64 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Shakers et maracas (test) | test (hors dépôt) | 12 / 84 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Log drum DonMoja (test) | test (hors dépôt) | 2 / 2 | Log drums créés par DonMoja — droits détenus par l'auteur |
| Log drum amapiano 2 (test) | test (hors dépôt) | 5 / 5 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Marimba (test) | test (hors dépôt) | 4 / 4 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Kalimba (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Saxophone (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Trompette (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Flûte (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Piano électrique (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Percussions du Maghreb (test) | test (hors dépôt) | 8 / 64 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Tabla (test) | test (hors dépôt) | 4 / 36 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Basse 808 (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Synthé, one-shots (test) | test (hors dépôt) | 2 / 2 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Steel drum (test) | test (hors dépôt) | 1 / 1 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Petites percussions (test) | test (hors dépôt) | 35 / 85 | Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer |
| Accords de claviers (test) | test (hors dépôt) | 12 / 84 | soundpacks.com (packs gratuits) — redistribution dans un plugin à confirmer |

### Sons du ZIP à confirmer avant la version commerciale

- Pack « ONE SHOTS AFRO PERCU » : beaucoup de fichiers viennent de packs commerciaux (préfixes LPSP, LS-HHI, LS-HHD, SLIZ, KS4, ADK, AFP, LCHZ, SAINT6, Dshuffle…) ; certains portent des noms d'artistes (« Pharrell Trumpet », « Eminem Synth2 », « Hobby - Chief Keef ») : **ne pas les inclure dans la version publique** sans licence écrite. Ils ne sont pas dans le dépôt GitHub.
- Packs soundpacks.com (xylophone, guitare acoustique, ukulélé, claviers) : gratuits pour la production musicale ; la revente/redistribution des sons dans un instrument est en général interdite → à vérifier auprès de soundpacks.com.
- Log drums « by DonMoja » : sons de l'auteur, utilisables.
- Fichier illisible ignoré : Pandeiro/Woodblock.wav (en-tête WAV abîmé).

### Banques externes libres utilisées

- Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner — https://github.com/sgossner/VCSL — CC0 1.0. Attribution non requise (citée dans LICENCES.txt).

## Tests

- Moteur : 106/106 instruments chargés produisent du son ; justesse 211/225 notes ; niveaux calibrés ; aucune NaN à 44,1/48/96 kHz ; sortie −2,50 dB.
- Interface : navigation pays → ville → instrument, disparition des anciens noms, fermeture au clic hors carte, recherche (pays, villes, instruments), banque Fusion.
- À écouter dans FL Studio : justesse de quelques échantillons dont la racine est mesurée (ilimba, log drum SLIZ, piano électrique test).

## Mises à jour suivantes

À chaque mise à jour de contenu : +2 villes et +2 instruments par pays, au moins 1 nouvel instrument par nouvelle ville (tools/catalog.py). Les identifiants ne changent jamais.
