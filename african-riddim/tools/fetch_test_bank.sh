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
1lKLbf58HC4EklHd9JI0Zlr5l-ODn-6o6 446f87f45dffacf1eadd513256e3d7eaa3b4c02a4ea6e4e89143e2de5d7cb81a
1tVUthwGKGp4lCKmUO7wOt7KnQsK_YYIw 9543de112c6a3a07cb78ae5abc06fd72c6cbcdb76633cc18c8ec6d0974f353b0
1nuxYucelOGKtNzou6BivorJ02aViibLW 7be7cb6413f3f5996fb7307c75f5870cf41ca256be5f3fd6996f5dafa5c7f0e3
1FLU_rKHv2dYQnbqARbMeafGAWQWj_Fx4 17870596ebe2135b466c5d402b3535279c042f1762bb287043d8aa8913981b20
L
cat "$T"/p0 "$T"/p1 "$T"/p2 "$T"/p3 > "$OUT"; rm -rf "$T"; ls -l "$OUT"
