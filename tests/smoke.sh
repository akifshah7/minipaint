#!/bin/sh
# Smoke checks: run minipaint on a virtual screen, look at what the window
# shows, then close it and expect a clean exit.
#
#   smoke.sh <check> <minipaint binary> <work folder>
#
#   startup     the window opens showing a blank white canvas on grey, with toolbox and palette
#   pencil      one fast left-button drag leaves an unbroken black diagonal
#   palette     after a click on the red swatch, the same drag leaves a red diagonal
#   secondary   after a right click on the blue swatch, a right-button drag leaves a blue
#               diagonal across a black left-button one
#   eyedropper  the eyedropper takes blue from a line, and the pencil then draws in it
#   edge        a drag from the middle of the canvas into the grey beside it is cut off at the canvas edge
#   resize      dragging the corner handle makes the canvas 700x520, and the new area can be drawn on
set -eu

if [ "${1:-}" != "--on-screen" ]; then
    work=$3
    rm -rf "$work"
    mkdir -p "$work"
    TMPDIR=$work exec xvfb-run -a -s "-screen 0 1280x1024x24" "$0" --on-screen "$@"
fi

check=$2
bin=$3
work=$4

# Where things are in the 800x600 window.
canvas_left=44
canvas_top=8
red_swatch="200 580"
blue_swatch="424 580"
primary_box="20 580"
secondary_box="32 590"
pencil_button="18 18"
eyedropper_button="18 50"
# A spot on each tool button's face that its icon leaves clear.
pencil_face="6 6"
eyedropper_face="6 38"

"$bin" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT

window=$(timeout 10 xdotool search --sync --onlyvisible --name '^minipaint$' | head -n 1)
if [ -z "$window" ]; then
    echo "smoke: no minipaint window appeared" >&2
    exit 1
fi

# pixel <x> <y>: prints the colour of one window pixel as #RRGGBB.
pixel() {
    convert "xwd:$work/window.xwd" -crop "1x1+$1+$2" -depth 8 txt:- | sed -n 's/.*\(#[0-9A-Fa-f]\{6\}\).*/\1/p' | head -n 1
}

# canvas_pixel <x> <y>: the same for a canvas position.
canvas_pixel() {
    pixel $(($1 + canvas_left)) $(($2 + canvas_top))
}

# region_pixels <WxH+X+Y> <#RRGGBB>: prints how many pixels of a window region have that colour.
region_pixels() {
    convert "xwd:$work/window.xwd" -crop "$1" +repage -depth 8 -format '%c' histogram:info:- |
        awk -v colour="$2" 'index($0, colour) { n = $1 + 0 } END { print n + 0 }'
}

# canvas_pixels <#RRGGBB>: the same for the whole canvas.
canvas_pixels() {
    region_pixels "640x480+$canvas_left+$canvas_top" "$1"
}

# click <button> <x> <y>: one click at a window position.
click() {
    xdotool mousemove --sync --window "$window" "$2" "$3" click "$1"
}

# drag <button> <x0> <y0> <x1> <y1>: one jump between two canvas positions with a button held.
drag() {
    xdotool mousemove --sync --window "$window" $(($2 + canvas_left)) $(($3 + canvas_top)) mousedown "$1" \
        mousemove --sync --window "$window" $(($4 + canvas_left)) $(($5 + canvas_top)) mouseup "$1"
}

# Takes a fresh picture of the window and checks the parts around the canvas area.
frame_looks_right() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    [ "$(identify -format '%wx%h' "xwd:$work/window.xwd")" = "800x600" ] || return 1
    [ "$(pixel 0 0)" = "#C0C0C0" ] || return 1      # toolbox
    [ "$(pixel 36 0)" = "#808080" ] || return 1     # workspace, just right of the toolbox
    [ "$(pixel 790 559)" = "#808080" ] || return 1  # last row above the palette strip
    [ "$(pixel 790 560)" = "#C0C0C0" ] || return 1  # palette strip
    [ "$(pixel $red_swatch)" = "#FF0000" ] || return 1
    [ "$(pixel $blue_swatch)" = "#0000FF" ] || return 1
}

# canvas_is <width> <height>: the canvas ends where a canvas of that size should,
# with the resize handle just outside its bottom-right corner.
canvas_is() {
    [ "$(canvas_pixel 0 0)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel $(($1 - 1)) $(($2 - 1)))" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel "$1" $(($2 - 1)))" = "#808080" ] || return 1     # just right of the canvas
    [ "$(canvas_pixel $(($1 - 1)) "$2")" = "#808080" ] || return 1     # just below the canvas
    [ "$(canvas_pixel "$1" "$2")" = "#000000" ] || return 1             # the handle's frame
    [ "$(canvas_pixel $(($1 + 3)) $(($2 + 3)))" = "#FFFFFF" ] || return 1 # the handle's face
    [ "$(canvas_pixel $(($1 + 8)) $(($2 + 8)))" = "#808080" ] || return 1 # just past the handle
}

# The window with the canvas at its starting size.
window_looks_right() {
    frame_looks_right || return 1
    canvas_is 640 480 || return 1
}

# colours_are <primary> <secondary>: what the two colour boxes show.
colours_are() {
    [ "$(pixel $primary_box)" = "$1" ] || return 1
    [ "$(pixel $secondary_box)" = "$2" ] || return 1
}

# The current tool's button has a white face.
pencil_is_selected() {
    [ "$(pixel $pencil_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $eyedropper_face)" = "#C0C0C0" ] || return 1
}

eyedropper_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    [ "$(pixel $pencil_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $eyedropper_face)" = "#FFFFFF" ] || return 1
}

startup_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
    pencil_is_selected || return 1
}

# A drag from canvas 50,50 to 350,350 left an unbroken diagonal in the given colour and nothing else.
diagonal_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "$1" ] || return 1
    [ "$(canvas_pixel 200 200)" = "$1" ] || return 1
    [ "$(canvas_pixel 350 350)" = "$1" ] || return 1
    [ "$(canvas_pixel 49 49)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 351 351)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels "$1")" = "301" ] || return 1 # one per step, so no gaps
    [ "$(canvas_pixels '#FFFFFF')" = "306899" ] || return 1
}

pencil_looks_right() {
    diagonal_looks_right '#000000' || return 1
    colours_are '#000000' '#FFFFFF' || return 1
}

palette_looks_right() {
    diagonal_looks_right '#FF0000' || return 1
    colours_are '#FF0000' '#FFFFFF' || return 1
}

# A black diagonal, then a blue one drawn across it with the right button.
secondary_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 50)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 50 350)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#0000FF" ] || return 1 # where they cross, the later stroke wins
    [ "$(canvas_pixels '#0000FF')" = "301" ] || return 1
    [ "$(canvas_pixels '#000000')" = "300" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306599" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
}

# A blue diagonal from the right button, then a blue level line from the left
# button after the eyedropper took blue from the diagonal.
eyedropper_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 300)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 150 300)" = "#0000FF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "402" ] || return 1  # 301 on the diagonal, 101 on the level line
    [ "$(canvas_pixels '#FFFFFF')" = "306798" ] || return 1
    colours_are '#0000FF' '#0000FF' || return 1
    pencil_is_selected || return 1                       # the eyedropper hands back to the pencil
}

# A drag from canvas 320,240 to 716,292, which is 76 pixels right of the canvas:
# black on canvas columns 320..639 only, and the grey around the canvas untouched.
edge_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 320 240)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "320" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306880" ] || return 1
    [ "$(region_pixels 1x480+683+8 '#000000')" = "1" ] || return 1       # the last canvas column
    # All of the grey right of the canvas: 116x560 pixels less the 8x8 resize handle.
    [ "$(region_pixels 116x560+684+0 '#808080')" = "64896" ] || return 1
    [ "$(region_pixels 648x72+36+488 '#808080')" = "46656" ] || return 1 # all of the grey below it
    [ "$(region_pixels 648x8+36+0 '#808080')" = "5184" ] || return 1     # and above it
    [ "$(region_pixels 8x480+36+8 '#808080')" = "3840" ] || return 1     # and left of it
    colours_are '#000000' '#FFFFFF' || return 1
}

# The canvas after its handle was dragged 60 right and 40 down.
resized_looks_right() {
    frame_looks_right || return 1
    canvas_is 700 520 || return 1
    [ "$(region_pixels "700x520+$canvas_left+$canvas_top" '#FFFFFF')" = "364000" ] || return 1
    # Right of the bigger canvas: 56x560 pixels of grey less the 8x8 handle.
    [ "$(region_pixels 56x560+744+0 '#808080')" = "31296" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
}

# Then a level line across the old right edge, from canvas 600,500 to 690,500.
resized_and_drawn_looks_right() {
    frame_looks_right || return 1
    [ "$(canvas_pixel 600 500)" = "#000000" ] || return 1
    [ "$(canvas_pixel 690 500)" = "#000000" ] || return 1
    [ "$(region_pixels "700x520+$canvas_left+$canvas_top" '#000000')" = "91" ] || return 1
    [ "$(region_pixels "700x520+$canvas_left+$canvas_top" '#FFFFFF')" = "363909" ] || return 1
}

# Waits until the window passes the given check; it can be on screen a moment before it is painted.
wait_until() {
    tries=0
    until "$1"; do
        tries=$((tries + 1))
        if [ "$tries" -ge 50 ]; then
            echo "smoke: $2" >&2
            exit 1
        fi
        sleep 0.1
    done
}

wait_until startup_looks_right "the window does not show a blank 640x480 white canvas with toolbox and palette"

case "$check" in
startup) ;;
pencil)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    ;;
palette)
    click 1 $red_swatch
    drag 1 50 50 350 350
    wait_until palette_looks_right "a drag after clicking the red swatch did not leave an unbroken red diagonal"
    ;;
secondary)
    click 3 $blue_swatch
    drag 1 50 50 350 350
    drag 3 350 50 50 350
    wait_until secondary_looks_right "a right-button drag after right-clicking the blue swatch did not leave a blue diagonal"
    ;;
eyedropper)
    click 3 $blue_swatch
    drag 3 50 50 350 350
    click 1 $eyedropper_button
    wait_until eyedropper_is_selected "a click on the eyedropper button did not select it"
    click 1 $((200 + canvas_left)) $((200 + canvas_top))
    drag 1 50 300 150 300
    wait_until eyedropper_looks_right "the eyedropper did not take blue from the line for the pencil to draw with"
    ;;
edge)
    drag 1 320 240 716 292
    wait_until edge_looks_right "a drag from the canvas into the grey beside it was not cut off at the canvas edge"
    ;;
resize)
    # The handle of the 640x480 canvas, grabbed 3 pixels in.
    drag 1 643 483 703 523
    wait_until resized_looks_right "dragging the corner handle did not make the canvas 700x520 with white new area"
    drag 1 600 500 690 500
    wait_until resized_and_drawn_looks_right "the new area of the resized canvas could not be drawn on"
    ;;
*)
    echo "smoke: unknown check '$check'" >&2
    exit 1
    ;;
esac

kill -TERM "$pid"
trap - EXIT
status=0
wait "$pid" || status=$?
if [ "$status" -ne 0 ]; then
    echo "smoke: minipaint exited with status $status after being asked to quit" >&2
    exit 1
fi
