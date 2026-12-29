#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -std=c11 -Wall -Wextra -Werror -pedantic test.c -o "$out/core" -lm
cc -std=c11 -Wall -Wextra -Werror -pedantic -Imock test_adapter.c -o "$out/adapter"
"$out/core"
"$out/adapter"
cc -std=c11 -Wall -Wextra -Werror -pedantic -Imock test_restart.c -o "$out/restart"
"$out/restart"
cc -std=c11 -Wall -Wextra -Werror -pedantic test_gate.c -o "$out/gate" -lm
"$out/gate"
cc -std=c11 -Wall -Wextra -Werror -pedantic test_mosfet_ntc.c -o "$out/ntc" -lm
"$out/ntc"
cc -std=c11 -Wall -Wextra -Werror -pedantic -I. -Imock test_button_app.c -o "$out/button" -lm
"$out/button"
cc -std=c11 -Wall -Wextra -Werror -pedantic -I. -Imock test_monitor.c -o "$out/monitor" -lm
"$out/monitor"
cc -std=c11 -Wall -Wextra -Werror -pedantic -I. -Imock test_panel.c -o "$out/panel"
"$out/panel"
cc -std=gnu11 -Wall -Wextra -Werror test_supervisor.c -o "$out/supervisor" -lm
"$out/supervisor"
cc -std=gnu11 -O2 -Wall -Wextra -Werror -I. -Imock test_dock.c -o "$out/dock" -lm
"$out/dock"
cc -std=gnu11 -O2 -Wall -Wextra -Werror -I. -Imock test_rest.c -o "$out/rest" -lm
"$out/rest"
cc -std=gnu11 -Wall -Wextra -Werror test_view_log.c -o "$out/view" -lm
"$out/view"
