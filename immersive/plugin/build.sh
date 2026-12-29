# compiles the plugin's files at the same time
set -e; cd /tmp/lewd/src; O=/tmp/out/lobj; mkdir -p $O; rm -f $O/*.o
P=()
for f in menu hud game_boxes plugin; do x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -I/tmp/src/vise/sdk/include -I/tmp/src/vise/core/include -c $f.cpp -o $O/$f.o & P+=($!); done
for p in "${P[@]}"; do wait $p; done
x86_64-w64-mingw32-g++ -shared -s -static -o /tmp/out/immersive_ostim.asi $O/menu.o $O/hud.o $O/game_boxes.o $O/plugin.o -lpsapi; echo PLUGIN OK
