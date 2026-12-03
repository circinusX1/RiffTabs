#!/bin/bash

[[ -z $QT_PATH_VER ]] && echo "Need to: export QT_PATH_VER=/path/to/Qt/X.Y.Z" && exit 1


./qqmake.sh ../WebRiffStudio.pro
make
./llinuxdeployqt.sh

