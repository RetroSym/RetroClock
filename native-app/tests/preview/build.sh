#!/bin/sh
# builds tests/preview/preview: RetroClock's real UI code on the PC, drawn with FreeType
cd "$(dirname "$0")"
SRC=../../symbian; CORE=../../core
FILES="preview.cpp host_impl.cpp host_stubs.cpp $SRC/clockview.cpp $SRC/scr_alarms.cpp $SRC/scr_alarmedit.cpp $SRC/scr_world.cpp $SRC/scr_timers.cpp $SRC/scr_stopwatch.cpp $SRC/scr_bedtime.cpp $SRC/scr_pages.cpp $SRC/scr_ring.cpp $SRC/ui_gfx.cpp $SRC/clockmodel.cpp $SRC/engine.cpp $SRC/bmputil.cpp $SRC/tonegroups.cpp $(ls $CORE/*.cpp)"
${CXX:-g++} -std=gnu++98 -fshort-wchar -w -g -O1 -I inc -I $SRC -I $CORE -I /usr/include/freetype2 $FILES -lfreetype -o ${OUT:-/tmp}/rc-preview
