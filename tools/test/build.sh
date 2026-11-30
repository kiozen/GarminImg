#!/bin/bash
# usage: build.sh   builds enctest against the encoder's object files (build the encoder first)
# run:   ./enctest <out dir> <small.jpg>; <out dir> needs sparse.bin (>4 GB), sparse1.bin and sparse2.bin
#        (2.2 GB each), e.g. truncate -s 4300000000 sparse.bin; truncate -s 2200000000 sparse1.bin sparse2.bin
set -e
cd "$(dirname "$0")"
R=$(realpath ../..); B=$R/build
# the objects of the current encoder link: the build folder may still hold objects of removed sources
OBJS=$(ninja -C "$B" -t commands bin/encodeimg | tail -1 | tr ' ' '\n' | grep '\.o$' | grep -v 'main\.cpp\.o' |
  sed "s|^|$B/|")
c++ -I"$R/srcEncodeImg" -isystem "$R/srcCommon" -isystem /usr/include/gdal -std=c++17 -O2 -g enctest.cpp $OBJS \
  "$B/bin/libcommon.a" -lgdal -lproj -o enctest
echo "built $(pwd)/enctest"
