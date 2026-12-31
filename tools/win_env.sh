# To be read by the other scripts in Git Bash on Windows: . tools/win_env.sh
# Puts Microsoft's build tools with clang-cl, CMake and Ninja on the path, wherever Visual Studio or its Build Tools are installed.
if ! command -v clang-cl > /dev/null || [ -z "$INCLUDE" ]; then
  VS=$("$(cygpath "$PROGRAMFILES (x86)" 2>/dev/null || echo "/c/Program Files (x86)")/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath | tr -d '\r')
  [ -n "$VS" ] || { echo "No Visual Studio or Build Tools with the Clang tools found."; exit 1; }
  T=$(mktemp -d); printf '@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\r\n@set\r\n' "$VS" > "$T/env.bat"
  "$COMSPEC" //c "$(cygpath -w "$T/env.bat")" 2> /dev/null | tr -d '\r' > "$T/env"
  for k in INCLUDE LIB LIBPATH; do export "$k=$(sed -n "s/^$k=//p" "$T/env")"; done
  P=$(sed -n 's/^[Pp][Aa][Tt][Hh]=//p' "$T/env"); I="$VS\\Common7\\IDE\\CommonExtensions\\Microsoft\\CMake"
  export PATH="$(cygpath -p "$VS\\VC\\Tools\\Llvm\\x64\\bin;$I\\CMake\\bin;$I\\Ninja;$P")"; rm -r "$T"
fi
