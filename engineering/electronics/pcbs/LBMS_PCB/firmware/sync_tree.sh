#!/bin/sh
# Copy the board application into a VESC Express tree (main/hwconf/longshot/app).
# The files in this folder are the originals, the copies in the patch are generated.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
app="${1:?usage: sync_tree.sh <vesc_express>}/main/hwconf/longshot/app"
mkdir -p "$app"
for f in port_rule.h precharge.h button_app.h mosfet_ntc.h supervisor.h panel_view.h epd_ssd1681.h sd_log.h \
         longshot_button/longshot_button.c longshot_button/longshot_button.h \
         longshot_button/longshot_panel.c longshot_button/longshot_panel.h \
         longshot_button/board_inputs.h longshot_app/ls_app.c; do cp "$here/$f" "$app/"; done
