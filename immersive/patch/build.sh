set -e
S=$1; OUT=$2; B=$(dirname $OUT)/obj; rm -rf $B; mkdir -p $B
X=/opt/xwin; INC="/imsvc $X/crt/include /imsvc $X/sdk/include/ucrt /imsvc $X/sdk/include/um /imsvc $X/sdk/include/shared"
llvm-lib-18 /nologo /machine:x64 /def:$S/sdk/ViceHook.def /out:$B/ViceHook.lib >/dev/null
clang-cl-18 /nologo /std:c++20 /O2 /MT /EHa /utf-8 -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH $INC /I$S/src /I$S/sdk $EXTRA /c $S/src/OStimGTA.cpp /Fo$B/OStimGTA.obj -Wno-everything -Werror=return-type
lld-link-18 /nologo /dll /out:$OUT $B/OStimGTA.obj $B/ViceHook.lib user32.lib kernel32.lib /libpath:$X/crt/lib/x86_64 /libpath:$X/sdk/lib/um/x86_64 /libpath:$X/sdk/lib/ucrt/x86_64
echo BUILD OK
