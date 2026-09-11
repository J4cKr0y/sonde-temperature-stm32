#!/bin/bash
# Demo automatisee : lance Renode plusieurs fois de suite, une
# temperature differente a chaque fois, et affiche le resultat de
# chaque lecture. Une seule commande, aucune intervention manuelle,
# aucune fenetre graphique a fermer entre deux essais.
#
# Pourquoi ce detour plutot qu'une seule session continue ? Parce que
# la toute premiere lecture au demarrage s'est averee fiable a 100%
# sur des dizaines de tests, alors que faire boucler indefiniment le
# firmware au sein d'une meme session Renode a revele un comportement
# instable et non totalement elucide, specifique a ce modele de carte
# dans cette version de Renode (diagnostique en detail dans
# docs/BUILD.md et l'historique du projet). Ce script contourne le
# probleme en s'appuyant uniquement sur le mecanisme dont la fiabilite
# a ete demontree de maniere repetee.

set -e
cd "$(dirname "$0")"

TEMPS=(23.0 28.5 15.0 35.5 21.75)

echo "=== Demo automatisee : sonde de temperature STM32 + TMP102 (Renode) ==="
echo ""

for temp in "${TEMPS[@]}"; do
    outfile="/tmp/uart_output_${temp}.txt"
    rm -f "$outfile"

    renode --disable-xwt --console \
        -e "\$temp=$temp; \$outfile=@$outfile" \
        run_once.resc > /tmp/renode_log_${temp}.txt 2>&1 || true

    echo "--- Temperature simulee reglee a ${temp} C ---"
    if [ -f "$outfile" ]; then
        cat "$outfile"
    else
        echo "(aucune sortie capturee -- voir /tmp/renode_log_${temp}.txt pour le detail)"
    fi
    echo ""
done

echo "=== Fin de la demo ==="
