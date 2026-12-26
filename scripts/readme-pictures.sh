#!/usr/bin/env bash
set -u

[ "$#" -eq 2 ] || { echo "usage: readme-pictures <gallery folder> <pictures folder>" >&2; exit 2; }
tour=(ui-01-effects fx-09-two-chosen fx-06b-pack-annotations fg-03-on all-02-frame-generation all-03-scaling ui-11-gpus ui-10-performance ui-09-settings all-07-hud)
panels=(ui-01-effects fx-09-two-chosen fg-03-on all-02-frame-generation all-03-scaling ui-11-gpus ui-10-performance ui-09-settings)
panel_in_a_720p_window=448x720+0+0
frames=()
for state in "${tour[@]}" "${panels[@]}"; do
    [ -f "$1/$state.png" ] || { echo "the gallery $1 has no $state.png" >&2; exit 1; }
done
for state in "${tour[@]}"; do frames+=("$1/$state.png"); done
magick -delay 200 -loop 0 "${frames[@]}" -resize 960x -layers Optimize "$2/tour.gif" || { echo "the GIF could not be made" >&2; exit 1; }
for state in "${panels[@]}"; do
    magick "$1/$state.png" -crop "$panel_in_a_720p_window" +repage "$2/$state.png" || { echo "$state.png could not be cut to the panel" >&2; exit 1; }
done
echo "wrote tour.gif from ${#tour[@]} gallery states and ${#panels[@]} pictures of the panel to $2"
