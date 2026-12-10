#!/bin/bash
# Compilation seulement : récupère la banque de test (hors dépôt public) et la place dans bank/ pour l'installeur.
# L'utilisateur ne télécharge rien : la banque est DANS l'installeur (règle Room Labs du 02/12/2026).
set -e
cd "$(dirname "$0")/.."
OUT=bank/AfricanRiddim_Test.afrb; T="$(mktemp -d)"; k=0
while read -r id h; do
  curl -fsSL --retry 4 -o "$T/p$k" "https://drive.usercontent.google.com/download?id=$id&export=download&confirm=t"
  got=$( (sha256sum "$T/p$k" 2>/dev/null || shasum -a 256 "$T/p$k") | awk '{print $1}')
  [ "$got" = "$h" ] || { echo "partie $k : empreinte incorrecte"; exit 1; }
  k=$((k+1))
done <<'L'
1QoX5m0k2T4GDHX6ufmsGHNMAAT41n5rQ 9e11b34d8adc1567ac8a3a1c665ae9401b0578a7080f0fa8e420915928ef8586
1xKayEXtn99ZmQQYWIA9wkx2UFOZDMLzh 0523c687fd1164cdccf2b31146033ed2be35474dff11c446cf9022a1a3300e83
1gi3EcgCBSMyOzpYTj5-x838Akdz7WSUE 47762fd91e9c6832155110c4a54e41dd14a70d619e8e734fab4dc9c68b356ff7
14bQpvk6UrWh4YqagzV8AzEFd5rk7dUGE 52269fc6b43ce8a53bc262cb31f0f7a1b4f12f6b92ffbabacb3e678609cd7c24
1OIt4v_xa6x_eHHSvZi-tREO8-Q8CALoO 0759f033f742b304d4b5b93d10a5a0fd79acc9247c06411506118053ed85fbf4
1NzvhlMY6wmqyX-ByjUU0IM6u7IjjFk3b 1513d69c8ef2bbfddcb598cf49c1e5afe1537868db0eb94fea116e175d62d3ee
12EXK2v2RUnrEWaIzD7QE7BcB27UyOZK4 1b60344adad03c138c971f8c354b8b43a40240bfb745aa5d0ce29e6a12728123
L
cat $(for i in $(seq 0 $((k-1))); do echo "$T/p$i"; done) > "$OUT"; rm -rf "$T"; ls -l "$OUT"
