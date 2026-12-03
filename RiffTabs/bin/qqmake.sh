#!/bin/bash
# qqmake.bat — wrapper that forces Qt 6.7.3 for qmake
# Usage: ./qqmake.bat [qmake arguments]
# Example: ./qqmake.bat ../WebRiffStudio.pro

<<<<<<< HEAD:bin/qqmake.sh
QT_ROOT="${QT_PATH_AND_VER}/gcc_64"
=======
QT_ROOT="$QT_PATH_VER/gcc_64"
>>>>>>> 5683d94 (new muzic):RiffTabs/bin/qqmake.sh

# Make sure the Qt VER tools and libraries are used
export PATH="$QT_ROOT/bin:$PATH"
export LD_LIBRARY_PATH="$QT_ROOT/lib:${LD_LIBRARY_PATH}"
export QTDIR="$QT_ROOT"
export QMAKE="$QT_ROOT/bin/qmake"

# Optional but useful so qmake finds the correct mkspecs
export QMAKESPEC="$QT_ROOT/mkspecs/linux-g++"

# Run the real qmake with all arguments that were passed to this script
exec "$QMAKE" "$@"

