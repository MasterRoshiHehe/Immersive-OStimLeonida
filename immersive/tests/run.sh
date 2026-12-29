cd /tmp/w; env -i PATH=$PATH HOME=/root WINEPREFIX=/tmp/wp WINEDEBUG=-all WINEDLLOVERRIDES="xinput1_4=n;xaudio2_9,xaudio2_8,xaudio2_7=" timeout ${T:-150} wine h.exe > out.txt 2>&1; echo rc $?
