#!/bin/sh
# Smoke checks: run minipaint on a virtual screen, look at what the window
# shows, then close it and expect a clean exit.
#
#   smoke.sh <check> <minipaint binary> <work folder>
#
#   startup     the window opens showing a blank white canvas on grey, with toolbox and palette
#   pencil      one fast left-button drag leaves an unbroken black diagonal
#   undo        Ctrl+Z takes back the last pencil stroke and leaves the one before it whole;
#               a second Ctrl+Z takes that one back too, and a third does nothing
#   redo        Ctrl+Y brings back, one at a time, two pencil strokes that Ctrl+Z took back;
#               after a new stroke is drawn, Ctrl+Y no longer brings back an undone one
#   undo_shape  Ctrl+Z takes back a filled rectangle drawn over a pencil stroke and leaves the
#               stroke whole; a second Ctrl+Z takes back the stroke
#   undo_resize Ctrl+Z gives a canvas cropped to 300x200 its size back, with the part of a
#               stroke that was cropped off; Ctrl+Y crops it again
#   undo_move   Ctrl+Z puts a moved selection's pixels back where they were and fills the hole,
#               while they still float and after they are put down; Ctrl+Y moves them again
#   undo_delete Ctrl+Z brings back what the Delete key wiped from a selected box, and the moved
#               pixels it threw away, and then goes on to what was drawn before; Ctrl+Y deletes again
#   undo_paste  Ctrl+Z throws a pasted box away while it floats, and takes it off the picture
#               once it has been put down; Ctrl+Y puts it back, and Ctrl+Z goes on to what was
#               drawn before the paste
#   palette     after a click on the red swatch, the same drag leaves a red diagonal
#   secondary   after a right click on the blue swatch, a right-button drag leaves a blue
#               diagonal across a black left-button one
#   eyedropper  the eyedropper takes blue from a line, and the pencil then draws in it
#   line        with the line tool, a held drag shows only the line to where the mouse is now,
#               and letting go draws it
#   rectangle   with the rectangle tool, a held drag shows only the outline of the box to where
#               the mouse is now, and letting go draws it
#   filled      with the filled style chosen, the rectangle tool shows and draws a solid block,
#               and goes back to outlines when the outline style is chosen again
#   ellipse     with the ellipse tool, a held drag shows only the ellipse that fits the box to
#               where the mouse is now, and letting go draws it
#   filled_ellipse  with the filled style chosen, the ellipse tool shows and draws a solid
#               ellipse; the rectangle tool has the same style; and the ellipse goes back
#               to outlines when the outline style is chosen again
#   fill        with the bucket, a click inside a rectangle outline fills just the inside with
#               the primary colour, a right click outside it fills all around it with the
#               secondary colour, and Ctrl+Z takes back one fill at a time
#   layer       a click on the layer button puts a see-through layer on top, shown by a second
#               mark under the button; a block drawn on it covers the picture and, moved away,
#               leaves the picture whole; Ctrl+Z takes back the move, the block and the layer
#   layer_pick  a click on the bottom layer's mark makes it the layer drawn on: a block drawn then
#               goes under what is on the top layer; a click on the top mark goes back, and
#               Ctrl+Z still takes back the block on the bottom layer
#   layer_delete  a click on the delete button takes away the layer drawn on with what is on it,
#               and Ctrl+Z brings it back; the bottom layer can be deleted too, which leaves
#               the layer above it over the checkerboard; the button is dim with one layer
#   layer_hide  a right click on a layer's mark hides the layer and gives the mark a dashed frame,
#               and another shows it again; nothing is drawn on a hidden layer; with the
#               bottom layer hidden the top one shows over the checkerboard
#   layer_move  a click on the down button puts the layer drawn on under the one below it, where
#               that one covers it, and a click on the up button puts it back on top; Ctrl+Z
#               and Ctrl+Y take a move back and do it again; the arrows are dim at the ends
#   select      with the select tool, a held drag shows only a dashed outline around the box to
#               where the mouse is now; letting go keeps it, a click or another tool drops it,
#               and the picture is never changed
#   move        with the select tool, a drag that starts inside the box carries its pixels with
#               the mouse and leaves a hole in the secondary colour; a second move leaves no
#               second hole, and a click outside the box puts the pixels down
#   delete      with a box selected, the Delete key fills it with the secondary colour and
#               drops the selection; with a moved box, it throws the moved pixels away
#   paste       Ctrl+C copies the selected box and Ctrl+V pastes the copy as a floating
#               selection in the canvas's top-left corner, which can be moved without leaving
#               a hole; pasting with another tool chooses the select tool
#   cut         Ctrl+X fills the selected box with the secondary colour and drops the
#               selection; Ctrl+Z brings back what it wiped and Ctrl+Y cuts again; and
#               Ctrl+V then pastes what was in the box
#   edge        a drag from the middle of the canvas into the grey beside it is cut off at the canvas edge
#   resize      dragging the corner handle makes the canvas 700x520, and the new area can be drawn on
#   open        started with the name of a PNG file, the window shows that picture on a canvas of
#               its size, see-through parts over the checkerboard, and it can be drawn on
#   open_new    started with the name of a file that does not exist, the window shows a blank
#               white canvas, and the file is not made
#   open_refused  started with a file that cannot be read as a picture, the program prints why
#               and quits without opening a window
#   save        started with the name of a file that does not exist, Ctrl+S makes the file, holding
#               what was drawn; with a second layer, the file holds both as one picture, and
#               without the layer while it is hidden
#   save_opened started with the name of a PNG file, Ctrl+S writes the picture back to that file
#               with what was drawn on it, see-through and half see-through parts as they were
#   save_refused  started with no file, Ctrl+S saves nothing, the program prints why and
#               carries on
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
black_swatch="60 580"
red_swatch="200 580"
blue_swatch="424 580"
primary_box="20 580"
secondary_box="32 590"
pencil_button="18 18"
eyedropper_button="18 50"
line_button="18 82"
# A spot on each tool button's face that its icon leaves clear.
pencil_face="6 6"
eyedropper_face="6 38"
line_face="6 70"
rectangle_button="18 114"
rectangle_face="6 102"
ellipse_button="18 146"
ellipse_face="6 134"
select_button="18 178"
select_face="6 166"
fill_button="18 210"
fill_face="6 198"
# The two style buttons below the tool buttons, which are there while the rectangle tool
# or the ellipse tool is selected.
outline_style_button="18 249"
filled_style_button="18 281"
outline_style_face="6 237"
filled_style_face="6 269"
# A spot on the frame of the first style button: toolbox grey when the style buttons are away.
style_frame="4 235"
# The four layer buttons below those: the one that adds a layer, with a spot on its face, the
# one that deletes the layer drawn on, with a spot on its icon's minus sign, and the two that
# move that layer up and down, each with a spot on its icon's arrow. Then spots on the marks
# under them: one mark for each layer, the top layer's first. A click on a mark's face chooses
# its layer.
layer_button="18 320"
layer_face="6 308"
delete_layer_button="18 352"
delete_layer_ink="20 347"
layer_up_button="18 384"
layer_up_ink="21 377"
layer_down_button="18 416"
layer_down_ink="21 409"
top_mark_face="18 438"
second_mark_frame="4 444"
second_mark_face="18 446"
third_mark_frame="4 452"
# A spot on the top edge of each of the first two marks that is frame while the mark's layer
# shows and a gap, toolbox grey, while it is hidden. A right click on a mark's face hides its
# layer or shows it again.
top_mark_gap="6 436"
second_mark_gap="6 444"

# What minipaint is started with: nothing, or the name of a picture.
case "$check" in
open | save_opened)
    # 300x200: the left half red with a blue block in it, the right half see-through
    # with a block of half see-through green in it.
    convert -size 300x200 xc:none +antialias -fill '#FF0000' -draw 'rectangle 0,0 149,199' \
        -fill '#0000FF' -draw 'rectangle 40,40 99,99' -fill '#00800080' -draw 'rectangle 200,100 249,149' \
        -depth 8 "PNG32:$work/picture.png"
    set -- "$work/picture.png"
    ;;
open_new | save)
    set -- "$work/new.png"
    ;;
open_refused)
    # refused <status> <message> <arguments>: started with those arguments, minipaint quits by
    # itself with that status, having printed that message and nothing else. It is given no
    # screen, so had it gone on to open a window, the message would be about that.
    refused() {
        expected_status=$1
        expected_message=$2
        shift 2
        status=0
        env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEODRIVER=x11 timeout 10 "$bin" "$@" > "$work/said.txt" 2>&1 || status=$?
        if [ "$status" -ne "$expected_status" ] || [ "$(cat "$work/said.txt")" != "$expected_message" ]; then
            echo "smoke: minipaint $* exited with status $status and said:" >&2
            cat "$work/said.txt" >&2
            echo "smoke: expected status $expected_status and: $expected_message" >&2
            exit 1
        fi
    }
    echo "not a picture at all" > "$work/notes.png"
    refused 1 "minipaint: cannot open $work/notes.png: not a PNG file" "$work/notes.png"
    : > "$work/empty.png"
    refused 1 "minipaint: cannot open $work/empty.png: not a PNG file" "$work/empty.png"
    convert rose: "PNG32:$work/whole.png"
    head -c 2000 "$work/whole.png" > "$work/cut.png"
    refused 1 "minipaint: cannot open $work/cut.png: the file is cut off" "$work/cut.png"
    convert rose: "PNG64:$work/deep.png"
    refused 1 "minipaint: cannot open $work/deep.png: the picture is 16-bit RGBA, and so far only pictures of 8 bits or fewer that are not interlaced can be opened" "$work/deep.png"
    refused 2 "usage: minipaint [file.png]" "$work/whole.png" "$work/whole.png"

    # With a file it can read, the same start gets as far as asking for a window.
    status=0
    env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEODRIVER=x11 timeout 10 "$bin" "$work/whole.png" > "$work/said.txt" 2>&1 || status=$?
    if [ "$status" -ne 1 ] || ! grep -q '^minipaint: cannot start SDL: ' "$work/said.txt"; then
        echo "smoke: with no screen, minipaint did not stop at opening its window for a file it can read" >&2
        exit 1
    fi
    exit 0
    ;;
*)
    set --
    ;;
esac

if [ "$check" = save_refused ]; then
    # What it prints is part of the check.
    "$bin" "$@" 2> "$work/said.txt" &
else
    "$bin" "$@" &
fi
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

# file_pixels <file> <#RRGGBBAA>: prints how many pixels of a PNG file have that colour and
# alpha, as ImageMagick reads the file. A file that is not there or not whole gives 0.
file_pixels() {
    convert "$1" -depth 8 -alpha on -format '%c' histogram:info:- 2> /dev/null |
        awk -v colour="$2 " 'index($0, colour) { n = $1 + 0 } END { print n + 0 }'
}

# file_is <file> <width> <height>: the file is a picture of that size.
file_is() {
    [ "$(identify -format '%wx%h' "$1" 2> /dev/null)" = "$2x$3" ] || return 1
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

# move_to <x> <y>: moves the mouse to a canvas position, leaving the buttons as they are.
move_to() {
    xdotool mousemove --sync --window "$window" $(($1 + canvas_left)) $(($2 + canvas_top))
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

# only_selected <face>: that tool button has the white face of the current tool, and no other has.
only_selected() {
    for face in "$pencil_face" "$eyedropper_face" "$line_face" "$rectangle_face" "$ellipse_face" \
        "$select_face" "$fill_face"; do
        if [ "$face" = "$1" ]; then
            [ "$(pixel $face)" = "#FFFFFF" ] || return 1
        else
            [ "$(pixel $face)" = "#C0C0C0" ] || return 1
        fi
    done
}

pencil_is_selected() {
    only_selected "$pencil_face"
}

eyedropper_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$eyedropper_face"
}

line_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$line_face"
}

# styles_show <outline face> <filled face>: the style buttons are there, with faces of
# these colours. The style in use has a white face, like the current tool.
styles_show() {
    [ "$(pixel $style_frame)" = "#404040" ] || return 1
    [ "$(pixel $outline_style_face)" = "$1" ] || return 1
    [ "$(pixel $filled_style_face)" = "$2" ] || return 1
}

rectangle_outline_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$rectangle_face" || return 1
    styles_show '#FFFFFF' '#C0C0C0' || return 1
}

rectangle_filled_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$rectangle_face" || return 1
    styles_show '#C0C0C0' '#FFFFFF' || return 1
}

ellipse_outline_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$ellipse_face" || return 1
    styles_show '#FFFFFF' '#C0C0C0' || return 1
}

ellipse_filled_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$ellipse_face" || return 1
    styles_show '#C0C0C0' '#FFFFFF' || return 1
}

select_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$select_face" || return 1
    [ "$(pixel $style_frame)" = "#C0C0C0" ] || return 1 # no style buttons for the select tool
}

fill_is_selected() {
    xwd -silent -id "$window" -out "$work/window.xwd" || return 1
    only_selected "$fill_face" || return 1
    [ "$(pixel $style_frame)" = "#C0C0C0" ] || return 1 # no style buttons for the bucket
}

# A black rectangle outline with corners at canvas 100,100 and 299,249, and nothing else.
fill_box_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 299 249)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "696" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306504" ] || return 1
}

# The inside of the box is red, right up to the outline, and nothing outside it is.
fill_inside_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 101 101)" = "#FF0000" ] || return 1
    [ "$(canvas_pixel 298 248)" = "#FF0000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "29304" ] || return 1 # 198 x 148
    [ "$(canvas_pixels '#000000')" = "696" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "277200" ] || return 1
    only_selected "$fill_face" || return 1
}

# All around the box is blue, out to the canvas's corners; the box and its inside are as they were.
fill_outside_looks_right() {
    frame_looks_right || return 1
    [ "$(canvas_pixel 0 0)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 639 479)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 640 479)" = "#808080" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "277200" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "29304" ] || return 1
    [ "$(canvas_pixels '#000000')" = "696" ] || return 1
    only_selected "$fill_face" || return 1
}

# The layer buttons with one mark under them, white: the picture has one layer. The icons of
# the delete button and the two arrows are dim, since the only layer cannot be deleted or moved.
one_layer_shows() {
    [ "$(pixel $layer_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $delete_layer_ink)" = "#808080" ] || return 1
    [ "$(pixel $layer_up_ink)" = "#808080" ] || return 1
    [ "$(pixel $layer_down_ink)" = "#808080" ] || return 1
    [ "$(pixel $top_mark_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $top_mark_gap)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_frame)" = "#C0C0C0" ] || return 1
}

# Two marks: the top layer's white, since the tools draw on it, and the bottom layer's grey.
# That layer can go down and not up.
two_layers_show() {
    [ "$(pixel $layer_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $delete_layer_ink)" = "#000000" ] || return 1
    [ "$(pixel $layer_up_ink)" = "#808080" ] || return 1
    [ "$(pixel $layer_down_ink)" = "#000000" ] || return 1
    [ "$(pixel $top_mark_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $top_mark_gap)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_frame)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $second_mark_gap)" = "#404040" ] || return 1
    [ "$(pixel $third_mark_frame)" = "#C0C0C0" ] || return 1
}

# Two marks, the top layer's white with a dashed frame: it is drawn on, and hidden.
top_layer_is_hidden() {
    [ "$(pixel $top_mark_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $top_mark_gap)" = "#C0C0C0" ] || return 1
    [ "$(pixel $second_mark_frame)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $second_mark_gap)" = "#404040" ] || return 1
}

# Two marks, the bottom layer's with a dashed frame, and the top one's as ever.
bottom_layer_is_hidden() {
    [ "$(pixel $top_mark_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $top_mark_gap)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_frame)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_gap)" = "#C0C0C0" ] || return 1
}

# A solid red block with corners at canvas 100,100 and 299,249, and nothing else.
layer_red_block_is_whole() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#FF0000" ] || return 1
    [ "$(canvas_pixel 299 249)" = "#FF0000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "30000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "277200" ] || return 1
}

layer_block_looks_right() {
    layer_red_block_is_whole || return 1
    one_layer_shows || return 1
}

# The picture looks the same with a second layer on top of it.
layer_added_looks_right() {
    layer_red_block_is_whole || return 1
    two_layers_show || return 1
}

# Two marks again, but the bottom layer's is the white one: the tools draw on that layer,
# which can go up and not down.
bottom_layer_is_chosen() {
    [ "$(pixel $layer_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $layer_up_ink)" = "#000000" ] || return 1
    [ "$(pixel $layer_down_ink)" = "#808080" ] || return 1
    [ "$(pixel $top_mark_face)" = "#C0C0C0" ] || return 1
    [ "$(pixel $second_mark_frame)" = "#404040" ] || return 1
    [ "$(pixel $second_mark_face)" = "#FFFFFF" ] || return 1
    [ "$(pixel $third_mark_frame)" = "#C0C0C0" ] || return 1
}

# A solid blue block with corners at 200,150 and 399,349 covers a corner of the red one.
layer_blue_is_over_red() {
    window_looks_right || return 1
    [ "$(canvas_pixel 200 150)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 399 349)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 199 150)" = "#FF0000" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "40000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "20000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "247200" ] || return 1
}

layer_drawn_looks_right() {
    layer_blue_is_over_red || return 1
    two_layers_show || return 1
}

# The picture is the same, with the bottom layer chosen.
layer_picked_looks_right() {
    layer_blue_is_over_red || return 1
    bottom_layer_is_chosen || return 1
}

# A solid black block with corners at 250,200 and 449,399 lies under the blue one: only
# the part that sticks out below and to the right of it is seen.
layer_black_is_under_blue() {
    window_looks_right || return 1
    [ "$(canvas_pixel 250 200)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 399 349)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 400 349)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 449 399)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "40000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "20000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "17500" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "229700" ] || return 1
}

# The blue block is all there is, over the checkerboard.
layer_blue_is_alone() {
    frame_looks_right || return 1
    [ "$(canvas_pixel 200 150)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 399 349)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 0 0)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 8 0)" = "#C0C0C0" ] || return 1
    [ "$(canvas_pixel 108 100)" = "#C0C0C0" ] || return 1
    [ "$(canvas_pixel 639 479)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 640 479)" = "#808080" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "40000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "0" ] || return 1
}

# The bottom layer is gone.
layer_blue_alone_looks_right() {
    layer_blue_is_alone || return 1
    one_layer_shows || return 1
}

# The top layer is hidden: the red block under it shows whole.
layer_top_hidden_looks_right() {
    layer_red_block_is_whole || return 1
    top_layer_is_hidden || return 1
}

# The bottom layer is hidden: the top one shows as if there were nothing under it.
layer_bottom_hidden_looks_right() {
    layer_blue_is_alone || return 1
    bottom_layer_is_hidden || return 1
}

# The layer with the blue block has gone under the white one with the red block, which
# covers it, and is still the layer drawn on.
layer_moved_down_looks_right() {
    layer_red_block_is_whole || return 1
    bottom_layer_is_chosen || return 1
}

layer_under_looks_right() {
    layer_black_is_under_blue || return 1
    bottom_layer_is_chosen || return 1
}

layer_under_top_chosen_looks_right() {
    layer_black_is_under_blue || return 1
    two_layers_show || return 1
}

# The blue block is 100 further right, and where it was the red block is whole again:
# moving it left no hole in the picture under it.
layer_moved_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 300 150)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 499 349)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 299 249)" = "#FF0000" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "40000" ] || return 1
    [ "$(canvas_pixels '#FF0000')" = "30000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "237200" ] || return 1
    two_layers_show || return 1
}

startup_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
    pencil_is_selected || return 1
    [ "$(pixel $style_frame)" = "#C0C0C0" ] || return 1 # no style buttons for the pencil
}

# The picture the open check starts with is on a 300x200 canvas, shown as it is in the file.
opened_looks_right() {
    frame_looks_right || return 1
    [ "$(canvas_pixel 0 0)" = "#FF0000" ] || return 1
    [ "$(canvas_pixel 149 199)" = "#FF0000" ] || return 1
    [ "$(canvas_pixel 40 40)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 99 99)" = "#0000FF" ] || return 1
    [ "$(region_pixels "150x200+$canvas_left+$canvas_top" '#FF0000')" = "26400" ] || return 1
    [ "$(region_pixels "150x200+$canvas_left+$canvas_top" '#0000FF')" = "3600" ] || return 1
    # See-through: the checkerboard, in squares of 8, shows.
    [ "$(canvas_pixel 152 0)" = "#C0C0C0" ] || return 1
    [ "$(canvas_pixel 160 0)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 299 199)" = "#C0C0C0" ] || return 1
    # Half see-through green over the dark squares and over the light ones.
    [ "$(canvas_pixel 200 100)" = "#60A060" ] || return 1
    [ "$(canvas_pixel 208 100)" = "#7FBF7F" ] || return 1
    # The canvas ends where the picture does, with the resize handle at its corner.
    [ "$(canvas_pixel 300 199)" = "#808080" ] || return 1
    [ "$(canvas_pixel 299 200)" = "#808080" ] || return 1
    [ "$(canvas_pixel 300 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 303 203)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 308 208)" = "#808080" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
    pencil_is_selected || return 1
}

# A drag from canvas 20,180 to 280,180 left a black line across both halves of that picture.
opened_and_drawn_looks_right() {
    frame_looks_right || return 1
    [ "$(region_pixels "300x1+$canvas_left+$((180 + canvas_top))" '#000000')" = "261" ] || return 1
    [ "$(canvas_pixel 19 180)" = "#FF0000" ] || return 1
    [ "$(canvas_pixel 152 179)" = "#C0C0C0" ] || return 1
    [ "$(canvas_pixel 40 40)" = "#0000FF" ] || return 1
}

# For the save check: the file holds the 640x480 canvas with the black diagonal and nothing else.
saved_diagonal_is_in_the_file() {
    file_is "$work/new.png" 640 480 || return 1
    [ "$(file_pixels "$work/new.png" '#000000FF')" = "301" ] || return 1
    [ "$(file_pixels "$work/new.png" '#FFFFFFFF')" = "306899" ] || return 1
}

# Then with a red block from 100,100 to 199,199 on a second layer, over part of the diagonal:
# the file holds the two layers as one picture.
saved_layers_are_in_the_file() {
    file_is "$work/new.png" 640 480 || return 1
    [ "$(file_pixels "$work/new.png" '#FF0000FF')" = "10000" ] || return 1
    [ "$(file_pixels "$work/new.png" '#000000FF')" = "201" ] || return 1
    [ "$(file_pixels "$work/new.png" '#FFFFFFFF')" = "296999" ] || return 1
}

# For the save_opened check: the file holds the picture it was started with and the black line
# drawn from 20,180 to 280,180, across the red half and the see-through half.
saved_opened_is_in_the_file() {
    file_is "$work/picture.png" 300 200 || return 1
    [ "$(file_pixels "$work/picture.png" '#000000FF')" = "261" ] || return 1
    [ "$(file_pixels "$work/picture.png" '#FF0000FF')" = "26270" ] || return 1
    [ "$(file_pixels "$work/picture.png" '#0000FFFF')" = "3600" ] || return 1
    [ "$(file_pixels "$work/picture.png" '#00800080')" = "2500" ] || return 1
    [ "$(file_pixels "$work/picture.png" '#00000000')" = "27369" ] || return 1
}

# For the save_refused check: what the program has printed is why it could not save.
save_refused_is_said() {
    [ "$(cat "$work/said.txt")" = "minipaint: cannot save: minipaint was started without the name of a file" ] || return 1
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

# The blue stroke of the two above is taken back: the black one is whole again where they crossed.
undo_one_looks_right() {
    diagonal_looks_right '#000000' || return 1
    colours_are '#000000' '#0000FF' || return 1
}

# Both strokes are taken back; the colours stay as they were chosen.
undo_both_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
}

# The black diagonal, with two level lines of 101 pixels drawn after the blue stroke was
# taken back. The blue stroke has not come back.
redo_discarded_looks_right() {
    window_looks_right || return 1
    [ "$(region_pixels "101x1+$((50 + canvas_left))+$((320 + canvas_top))" '#000000')" = "101" ] || return 1
    [ "$(canvas_pixels '#000000')" = "503" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "0" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306697" ] || return 1
}

# A black diagonal with a black block, 100x50 from canvas 100,100, drawn over part of it.
undo_block_drawn_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 199 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 100 149)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5251" ] || return 1 # the block, and the 251 pixels of the diagonal outside it
    [ "$(canvas_pixels '#FFFFFF')" = "301949" ] || return 1
}

# The block is taken back: the diagonal is whole, and the filled rectangle tool is still chosen.
undo_block_taken_back_looks_right() {
    diagonal_looks_right '#000000' || return 1
    only_selected "$rectangle_face" || return 1
    styles_show '#C0C0C0' '#FFFFFF' || return 1
}

undo_all_taken_back_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
}

# The canvas with the black diagonal, cropped to 300x200 by its handle: the diagonal ends
# at the new bottom edge.
shrunk_looks_right() {
    frame_looks_right || return 1
    canvas_is 300 200 || return 1
    [ "$(canvas_pixel 199 199)" = "#000000" ] || return 1
    [ "$(region_pixels "300x200+$canvas_left+$canvas_top" '#000000')" = "150" ] || return 1
    [ "$(region_pixels "300x200+$canvas_left+$canvas_top" '#FFFFFF')" = "59850" ] || return 1
    # Right of the smaller canvas: 456x560 pixels of grey less the 8x8 handle.
    [ "$(region_pixels 456x560+344+0 '#808080')" = "255296" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
}

# After a third Ctrl+Z, a level line from canvas 50,300 to 150,300 is the only thing drawn.
undo_then_drawn_looks_right() {
    window_looks_right || return 1
    [ "$(region_pixels "101x1+$((50 + canvas_left))+$((300 + canvas_top))" '#000000')" = "101" ] || return 1
    [ "$(canvas_pixels '#000000')" = "101" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307099" ] || return 1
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

# The line tool with the left button held: pressed at canvas 50,50 and moved to 350,350.
line_preview_looks_right() {
    diagonal_looks_right '#000000' || return 1
    line_is_selected || return 1
}

# Then moved on to 350,50, still held, and later let go there: the diagonal is
# gone and a level line is in its place.
line_level_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "301" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306899" ] || return 1
    line_is_selected || return 1
}

# Then a blue right-button line from 200,0 down to 200,100, across the black one.
line_crossed_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 200 0)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 50)" = "#0000FF" ] || return 1 # where they cross, the later line wins
    [ "$(canvas_pixels '#0000FF')" = "101" ] || return 1
    [ "$(canvas_pixels '#000000')" = "300" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306799" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    line_is_selected || return 1
}

# The rectangle tool with the left button held: pressed at canvas 50,50 and moved to 350,350.
# The outline of a 301x301 box is shown and nothing inside it.
rectangle_preview_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "1200" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306000" ] || return 1
    rectangle_outline_is_selected || return 1
}

# Then moved back to 250,150, still held, and later let go there: the big outline is
# gone and a 201x101 one is in its place.
rectangle_smaller_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 100)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 50 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "600" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306600" ] || return 1
    rectangle_outline_is_selected || return 1
}

# Then a blue right-button box from 300,200 up and left to 150,100, across the black one.
rectangle_crossed_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 200)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 150 150)" = "#0000FF" ] || return 1 # where they cross, the later box wins
    [ "$(canvas_pixel 250 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 125)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "500" ] || return 1
    [ "$(canvas_pixels '#000000')" = "598" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306102" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    rectangle_outline_is_selected || return 1
}

# The rectangle tool with the filled style and the left button held: pressed at canvas 50,50
# and moved to 350,350. A solid 301x301 block is shown.
filled_preview_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 49 50)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 351 351)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "90601" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "216599" ] || return 1
    rectangle_filled_is_selected || return 1
}

# Then moved back to 250,150, still held, and later let go there: a 201x101 block
# and nothing left of the bigger one.
filled_smaller_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 251 151)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "20301" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "286899" ] || return 1
    rectangle_filled_is_selected || return 1
}

# Then, with the outline style chosen again, a blue right-button box from 300,200 up and
# left to 150,100: an outline only, part of it over the black block.
filled_then_outline_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 200)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 125)" = "#000000" ] || return 1 # inside both: the block still shows
    [ "$(canvas_pixel 275 150)" = "#FFFFFF" ] || return 1 # inside the outline only
    [ "$(canvas_pixels '#0000FF')" = "500" ] || return 1
    [ "$(canvas_pixels '#000000')" = "20150" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "286550" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    rectangle_outline_is_selected || return 1
}

# The ellipse tool with the left button held: pressed at canvas 50,50 and moved to 350,350.
# A circle 301 pixels across is shown, touching the middle of each side of that box.
ellipse_preview_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 200 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 50)" = "#FFFFFF" ] || return 1   # the box's corner
    [ "$(canvas_pixel 350 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#FFFFFF" ] || return 1 # the middle
    [ "$(canvas_pixels '#000000')" = "848" ] || return 1  # once round, one pixel wide
    [ "$(canvas_pixels '#FFFFFF')" = "306352" ] || return 1
    ellipse_outline_is_selected || return 1
}

# Then moved back to 250,150, still held, and later let go there: the circle is gone
# and an ellipse 201 wide and 101 high is in its place.
ellipse_smaller_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 50)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 150 100)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 200 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 350 200)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "448" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306752" ] || return 1
    ellipse_outline_is_selected || return 1
}

# Then a blue right-button ellipse in the box from 300,200 up and left to 150,100,
# across the black one. The two share two pixels, which the later one takes.
ellipse_crossed_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 225 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 225 200)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 150)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 150 150)" = "#0000FF" ] || return 1 # the bottom of the black one too
    [ "$(canvas_pixel 225 150)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "360" ] || return 1
    [ "$(canvas_pixels '#000000')" = "446" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306394" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    ellipse_outline_is_selected || return 1
}

# The ellipse tool with the filled style and the left button held: pressed at canvas 50,50
# and moved to 350,350. A solid disc 301 pixels across is shown.
filled_ellipse_preview_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 200 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#000000" ] || return 1 # the middle
    [ "$(canvas_pixel 95 95)" = "#000000" ] || return 1   # just inside the rim, towards the corner
    [ "$(canvas_pixel 93 93)" = "#FFFFFF" ] || return 1   # just outside it
    [ "$(canvas_pixel 50 50)" = "#FFFFFF" ] || return 1   # the box's corner
    [ "$(canvas_pixels '#000000')" = "71129" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "236071" ] || return 1
    ellipse_filled_is_selected || return 1
}

# Then moved back to 250,150, still held, and later let go there: a solid ellipse
# 201 wide and 101 high, and nothing left of the disc.
filled_ellipse_smaller_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 60 60)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "15945" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "291255" ] || return 1
    ellipse_filled_is_selected || return 1
}

# Then, with the outline style chosen again, a blue right-button ellipse in the box from
# 300,200 up and left to 150,100: an outline only, part of it over the black ellipse.
filled_ellipse_then_outline_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 225 100)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 225 200)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 150)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 200 125)" = "#000000" ] || return 1 # inside both: the black still shows
    [ "$(canvas_pixel 275 150)" = "#FFFFFF" ] || return 1 # inside the outline only
    [ "$(canvas_pixels '#0000FF')" = "360" ] || return 1
    [ "$(canvas_pixels '#000000')" = "15829" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "291011" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    ellipse_outline_is_selected || return 1
}

# A drag from canvas 320,240 to 716,292, which is 76 pixels right of the canvas:
# black on canvas columns 320..639 only, and the grey around the canvas untouched.
# The select tool with the left button held: pressed at canvas 50,50 and moved to 350,350.
# The outermost pixels of a 301x301 box show dashes four pixels long, black and white in
# turn; on the white canvas the black ones are what can be seen. Nothing else is shown.
select_preview_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 53 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 54 50)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 57 50)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 58 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 54)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 50 58)" = "#000000" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#000000" ] || return 1
    [ "$(canvas_pixel 200 200)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "600" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306600" ] || return 1
    select_is_selected || return 1
}

# Then moved back to 250,150, still held, and later let go there: the big outline is
# gone and that of a 201x101 box is in its place.
select_smaller_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 50 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 250 50)" = "#000000" ] || return 1
    [ "$(canvas_pixel 246 150)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 100)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 350 350)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "303" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306897" ] || return 1
    select_is_selected || return 1
}

# The canvas as it was at the start, with the select tool still selected.
select_nothing_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
    select_is_selected || return 1
}

# Then a right-button box from 300,200 up and left to 150,100: 151x101.
select_second_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 300 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 150 200)" = "#000000" ] || return 1
    [ "$(canvas_pixel 50 50)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "249" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "306951" ] || return 1
    colours_are '#000000' '#FFFFFF' || return 1
    select_is_selected || return 1
}

# The canvas as it was at the start, with the pencil selected again.
select_dropped_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "307200" ] || return 1
    pencil_is_selected || return 1
}

# For the move check: blue is the secondary colour, a solid black block has been drawn
# from 100,100 to 199,149, and the select tool has marked the 140x90 box from 80,80 to
# 219,169 around it.
move_marked_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 199 149)" = "#000000" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#000000')" = "5225" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "301975" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    select_is_selected || return 1
}

# Then the left button held: pressed inside the box at 150,120 and moved to 350,270. The
# box, the block and the white around it are 200 right and 150 down, and all of where the
# box was is blue.
move_held_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 80 80)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 250)" = "#000000" ] || return 1
    [ "$(canvas_pixel 399 299)" = "#000000" ] || return 1
    [ "$(canvas_pixel 285 235)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 280 230)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5227" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289373" ] || return 1
    select_is_selected || return 1
}

# Then moved back to 330,250, still held, and later let go there: the box and the block
# are 20 further left and up, with nothing left where they were held a moment ago.
move_on_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 280 230)" = "#000000" ] || return 1
    [ "$(canvas_pixel 379 279)" = "#000000" ] || return 1
    [ "$(canvas_pixel 390 290)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 399 299)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 410 310)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5227" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289373" ] || return 1
    select_is_selected || return 1
}

# Then a second move, 20 right and 10 down: the block is from 300,240 to 399,289, and
# there is still only the one hole.
move_again_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 240)" = "#000000" ] || return 1
    [ "$(canvas_pixel 399 289)" = "#000000" ] || return 1
    [ "$(canvas_pixel 290 235)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 280 220)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5231" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289369" ] || return 1
    select_is_selected || return 1
}

# move_put_down: the block is where it was moved to, the hole is where it came from, and
# the outline is gone.
move_put_down() {
    window_looks_right || return 1
    [ "$(canvas_pixel 80 80)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 300 240)" = "#000000" ] || return 1
    [ "$(canvas_pixel 399 289)" = "#000000" ] || return 1
    [ "$(canvas_pixel 280 220)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289600" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
}

move_put_down_looks_right() {
    move_put_down || return 1
    select_is_selected || return 1
}

move_kept_looks_right() {
    move_put_down || return 1
    pencil_is_selected || return 1
}

# For the undo_move, undo_delete, undo_paste and cut checks, which start as the move check
# does. The move, the delete, the paste or the cut is taken back: the block is where it was drawn, there is no hole and no outline.
undo_move_back_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 199 149)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "0" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "302200" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    select_is_selected || return 1
}

# The move by 180,130 is done again, put down: the block is from 280,230 to 379,279, the
# hole is where the box was, and there is no outline.
undo_move_redone_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 80 80)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 280 230)" = "#000000" ] || return 1
    [ "$(canvas_pixel 379 279)" = "#000000" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289600" ] || return 1
    select_is_selected || return 1
}

# For the delete check, which starts as the move check does. After the Delete key: all of
# the box from 80,80 to 219,169 is blue, the block in it included, and the outline is gone.
delete_wiped_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 80 80)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 220 169)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 79 80)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "12600" ] || return 1
    [ "$(canvas_pixels '#000000')" = "0" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "294600" ] || return 1
    colours_are '#000000' '#0000FF' || return 1
    select_is_selected || return 1
}

# Then the 60x60 box from 200,150 to 259,209, which has a corner of the blue in it, moved
# 200 right and 100 down: it floats there, and where it came from is all blue.
delete_floating_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 259 209)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 410 260)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 440 290)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 402 250)" = "#000000" ] || return 1 # a black dash, on the box's top edge
    [ "$(canvas_pixels '#0000FF')" = "16161" ] || return 1
    [ "$(canvas_pixels '#000000')" = "120" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "290919" ] || return 1
    select_is_selected || return 1
}

# After the Delete key again: the floating pixels and the outline are gone, and what is
# left is the two holes.
delete_thrown_away_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 259 209)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 410 260)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 402 250)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "15800" ] || return 1
    [ "$(canvas_pixels '#000000')" = "0" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "291400" ] || return 1
    select_is_selected || return 1
}

# For the paste check, which starts as the move check does. After Ctrl+C and Ctrl+V: the
# block and the box around it are as they were, without the outline, and a copy of the
# box is in the canvas's top-left corner with the outline around it.
paste_floating_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 199 149)" = "#000000" ] || return 1
    [ "$(canvas_pixel 219 169)" = "#FFFFFF" ] || return 1 # where a black dash was
    [ "$(canvas_pixel 20 20)" = "#000000" ] || return 1
    [ "$(canvas_pixel 119 69)" = "#000000" ] || return 1
    [ "$(canvas_pixel 120 69)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 139 89)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#000000')" = "10225" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "296975" ] || return 1
    select_is_selected || return 1
}

# Then the pasted box dragged from 50,40 to 350,290: it is 300 right and 250 down, and
# the corner it came from is white again, not blue.
paste_moved_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 20 20)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixel 320 270)" = "#000000" ] || return 1
    [ "$(canvas_pixel 419 319)" = "#000000" ] || return 1
    [ "$(canvas_pixel 300 250)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#0000FF')" = "0" ] || return 1
    [ "$(canvas_pixels '#000000')" = "10227" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "296973" ] || return 1
    select_is_selected || return 1
}

# Then a click outside the box: two blocks and no outline.
paste_put_down_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 100 100)" = "#000000" ] || return 1
    [ "$(canvas_pixel 320 270)" = "#000000" ] || return 1
    [ "$(canvas_pixel 300 250)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#000000')" = "10000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "297200" ] || return 1
    select_is_selected || return 1
}

# Then the pencil chosen and Ctrl+V again: the select tool is chosen, and a third block
# floats in the corner.
paste_again_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 20 20)" = "#000000" ] || return 1
    [ "$(canvas_pixel 139 89)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixels '#000000')" = "15225" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "291975" ] || return 1
    select_is_selected || return 1
}

# Then the pencil chosen again: the third block is put down where it was.
paste_kept_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 20 20)" = "#000000" ] || return 1
    [ "$(canvas_pixel 139 89)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "0" ] || return 1
    [ "$(canvas_pixels '#000000')" = "15000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "292200" ] || return 1
    pencil_is_selected || return 1
}

# For the cut check, which starts as the move check does and then, after Ctrl+X, looks as
# the delete check does after the Delete key. After Ctrl+V: the box that was cut, block
# and all, floats in the canvas's top-left corner, where it covers a corner of the blue.
cut_pasted_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 20 20)" = "#000000" ] || return 1
    [ "$(canvas_pixel 119 69)" = "#000000" ] || return 1
    [ "$(canvas_pixel 139 89)" = "#000000" ] || return 1 # a black dash, on the box's corner
    [ "$(canvas_pixel 130 85)" = "#FFFFFF" ] || return 1 # white from the box, over a corner of the blue
    [ "$(canvas_pixels '#0000FF')" = "12000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5225" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "289975" ] || return 1
    select_is_selected || return 1
}

# Then the pencil chosen: the pasted box is put down in the corner.
cut_kept_looks_right() {
    window_looks_right || return 1
    [ "$(canvas_pixel 150 120)" = "#0000FF" ] || return 1
    [ "$(canvas_pixel 20 20)" = "#000000" ] || return 1
    [ "$(canvas_pixel 139 89)" = "#FFFFFF" ] || return 1
    [ "$(canvas_pixels '#0000FF')" = "12000" ] || return 1
    [ "$(canvas_pixels '#000000')" = "5000" ] || return 1
    [ "$(canvas_pixels '#FFFFFF')" = "290200" ] || return 1
    pencil_is_selected || return 1
}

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

if [ "$check" = open ] || [ "$check" = save_opened ]; then
    wait_until opened_looks_right "the window does not show the picture it was started with on a 300x200 canvas"
else
    wait_until startup_looks_right "the window does not show a blank 640x480 white canvas with toolbox and palette"
fi

case "$check" in
startup) ;;
open)
    drag 1 20 180 280 180
    wait_until opened_and_drawn_looks_right "the opened picture could not be drawn on"
    ;;
open_new)
    if [ -e "$work/new.png" ]; then
        echo "smoke: starting with the name of a file that does not exist made the file" >&2
        exit 1
    fi
    ;;
save)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    if [ -e "$work/new.png" ]; then
        echo "smoke: the file was made before Ctrl+S was pressed" >&2
        exit 1
    fi
    xdotool key ctrl+s
    wait_until saved_diagonal_is_in_the_file "Ctrl+S did not make the file with the picture as it was drawn"
    click 1 $layer_button
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 199
    xdotool key ctrl+s
    wait_until saved_layers_are_in_the_file "Ctrl+S did not write the two layers to the file as one picture"
    click 3 $top_mark_face
    xdotool key ctrl+s
    wait_until saved_diagonal_is_in_the_file "Ctrl+S did not leave a hidden layer out of the file"
    move_to 400 300 # away from the mark: a move to where the mouse is already is waited for in vain
    click 3 $top_mark_face
    xdotool key ctrl+s
    wait_until saved_layers_are_in_the_file "Ctrl+S did not write a layer that was shown again"
    ;;
save_opened)
    drag 1 20 180 280 180
    wait_until opened_and_drawn_looks_right "the opened picture could not be drawn on"
    xdotool key ctrl+s
    wait_until saved_opened_is_in_the_file "Ctrl+S did not write the picture back to the file it was opened from"
    ;;
save_refused)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    xdotool key ctrl+s
    wait_until save_refused_is_said "Ctrl+S with no file to save to did not print why nothing was saved"
    xdotool key ctrl+z
    wait_until startup_looks_right "the program did not carry on after a save that could not be made"
    ;;
pencil)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    ;;
undo)
    click 3 $blue_swatch
    drag 1 50 50 350 350
    drag 3 350 50 50 350
    wait_until secondary_looks_right "two strokes that cross could not be drawn"
    xdotool key ctrl+z
    wait_until undo_one_looks_right "Ctrl+Z did not take back the last stroke and leave the one before it whole"
    xdotool key ctrl+z
    wait_until undo_both_looks_right "a second Ctrl+Z did not take back the first stroke"
    xdotool key ctrl+z
    drag 1 50 300 150 300
    wait_until undo_then_drawn_looks_right "a Ctrl+Z with nothing left to take back got in the way of drawing"
    ;;
redo)
    click 3 $blue_swatch
    drag 1 50 50 350 350
    drag 3 350 50 50 350
    wait_until secondary_looks_right "two strokes that cross could not be drawn"
    xdotool key ctrl+z
    xdotool key ctrl+z
    wait_until undo_both_looks_right "Ctrl+Z twice did not take back both strokes"
    xdotool key ctrl+y
    wait_until undo_one_looks_right "Ctrl+Y did not bring back the first stroke alone"
    xdotool key ctrl+y
    wait_until secondary_looks_right "a second Ctrl+Y did not bring back the second stroke across the first"
    xdotool key ctrl+y
    xdotool key ctrl+z
    wait_until undo_one_looks_right "Ctrl+Z after the two Ctrl+Y did not take the second stroke back again"
    drag 1 50 300 150 300
    xdotool key ctrl+y
    drag 1 50 320 150 320
    wait_until redo_discarded_looks_right "Ctrl+Y brought back an undone stroke after a new one was drawn"
    ;;
undo_resize)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    # The handle of the 640x480 canvas, grabbed 3 pixels in.
    drag 1 643 483 303 203
    wait_until shrunk_looks_right "dragging the corner handle did not crop the canvas to 300x200"
    xdotool key ctrl+z
    wait_until pencil_looks_right "Ctrl+Z did not give the canvas its size back with the cropped part of the stroke"
    xdotool key ctrl+y
    wait_until shrunk_looks_right "Ctrl+Y did not crop the canvas to 300x200 again"
    xdotool key ctrl+z
    xdotool key ctrl+z
    wait_until undo_all_taken_back_looks_right "Ctrl+Z twice did not undo the resize and then the stroke before it"
    ;;
undo_move)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    drag 1 150 120 330 250
    wait_until move_on_looks_right "the box could not be moved"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not put the floating pixels back where they were and fill the hole"
    xdotool key ctrl+y
    wait_until undo_move_redone_looks_right "Ctrl+Y did not move the pixels again and put them down"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not take back the move that Ctrl+Y brought back"
    drag 1 80 80 219 169
    drag 1 150 120 330 250
    drag 1 300 250 320 260
    click 1 $((520 + canvas_left)) $((420 + canvas_top))
    wait_until move_put_down_looks_right "a box moved twice could not be put down by a click outside it"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not take back a move of two drags that had been put down"
    xdotool key ctrl+z
    wait_until undo_all_taken_back_looks_right "a second Ctrl+Z did not take back the rectangle drawn before the move"
    ;;
undo_delete)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    xdotool key Delete
    wait_until delete_wiped_looks_right "the Delete key did not fill the selected box with blue and drop the selection"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not bring back what the Delete key wiped"
    xdotool key ctrl+y
    wait_until delete_wiped_looks_right "Ctrl+Y did not delete the box again"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not take back the delete that Ctrl+Y brought back"
    drag 1 80 80 219 169
    drag 1 150 120 330 250
    wait_until move_on_looks_right "the box could not be moved"
    xdotool key Delete
    wait_until delete_wiped_looks_right "the Delete key did not throw the moved pixels away and leave their hole"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not put the moved pixels that the Delete key threw away back where they were"
    xdotool key ctrl+z
    wait_until undo_all_taken_back_looks_right "a second Ctrl+Z did not take back the rectangle drawn before the delete"
    ;;
undo_paste)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    xdotool key ctrl+c
    xdotool key ctrl+v
    wait_until paste_floating_looks_right "Ctrl+C and Ctrl+V did not paste a copy of the box in the top-left corner"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not throw the pasted box away while it floated"
    xdotool key ctrl+v
    wait_until paste_floating_looks_right "Ctrl+V did not paste the copy again after Ctrl+Z threw it away"
    drag 1 50 40 350 290
    wait_until paste_moved_looks_right "the pasted box could not be moved, or left a hole"
    click 1 $((600 + canvas_left)) $((50 + canvas_top))
    wait_until paste_put_down_looks_right "a click outside the pasted box did not put it down"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not take a pasted box that had been put down off the picture"
    xdotool key ctrl+y
    wait_until paste_put_down_looks_right "Ctrl+Y did not put the pasted box back"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not take back the paste that Ctrl+Y brought back"
    xdotool key ctrl+z
    wait_until undo_all_taken_back_looks_right "a second Ctrl+Z did not take back the rectangle drawn before the paste"
    ;;
undo_shape)
    drag 1 50 50 350 350
    wait_until pencil_looks_right "a fast left-button drag did not leave an unbroken black diagonal"
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    wait_until undo_block_drawn_looks_right "a filled rectangle could not be drawn over a stroke"
    xdotool key ctrl+z
    wait_until undo_block_taken_back_looks_right "Ctrl+Z did not take back the filled rectangle and leave the stroke under it whole"
    xdotool key ctrl+z
    wait_until undo_all_taken_back_looks_right "a second Ctrl+Z did not take back the stroke drawn before the rectangle"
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
line)
    click 1 $line_button
    wait_until line_is_selected "a click on the line button did not select it"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until line_preview_looks_right "dragging with the line tool did not show the line so far"
    move_to 350 50
    wait_until line_level_looks_right "the line being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until line_level_looks_right "letting go did not leave the line as it was shown"
    click 3 $blue_swatch
    drag 3 200 0 200 100
    wait_until line_crossed_looks_right "a second line, with the right button, was not drawn across the first"
    ;;
rectangle)
    click 1 $rectangle_button
    wait_until rectangle_outline_is_selected "a click on the rectangle button did not select it and show its style buttons"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until rectangle_preview_looks_right "dragging with the rectangle tool did not show the outline so far"
    move_to 250 150
    wait_until rectangle_smaller_looks_right "the outline being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until rectangle_smaller_looks_right "letting go did not leave the rectangle as it was shown"
    click 3 $blue_swatch
    drag 3 300 200 150 100
    wait_until rectangle_crossed_looks_right "a second rectangle, with the right button, was not drawn across the first"
    ;;
filled)
    click 1 $rectangle_button
    wait_until rectangle_outline_is_selected "a click on the rectangle button did not select it and show its style buttons"
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "a click on the filled style button did not select it"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until filled_preview_looks_right "dragging with the filled style did not show a solid block"
    move_to 250 150
    wait_until filled_smaller_looks_right "the block being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until filled_smaller_looks_right "letting go did not leave the block as it was shown"
    click 3 $blue_swatch
    click 1 $outline_style_button
    wait_until rectangle_outline_is_selected "a click on the outline style button did not select it"
    drag 3 300 200 150 100
    wait_until filled_then_outline_looks_right "after going back to the outline style, an outline was not drawn"
    ;;
ellipse)
    click 1 $ellipse_button
    wait_until ellipse_outline_is_selected "a click on the ellipse button did not select it and show its style buttons"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until ellipse_preview_looks_right "dragging with the ellipse tool did not show the ellipse so far"
    move_to 250 150
    wait_until ellipse_smaller_looks_right "the ellipse being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until ellipse_smaller_looks_right "letting go did not leave the ellipse as it was shown"
    click 3 $blue_swatch
    drag 3 300 200 150 100
    wait_until ellipse_crossed_looks_right "a second ellipse, with the right button, was not drawn across the first"
    ;;
filled_ellipse)
    click 1 $ellipse_button
    wait_until ellipse_outline_is_selected "a click on the ellipse button did not select it and show its style buttons"
    click 1 $filled_style_button
    wait_until ellipse_filled_is_selected "a click on the filled style button did not select it"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until filled_ellipse_preview_looks_right "dragging with the filled style did not show a solid ellipse"
    move_to 250 150
    wait_until filled_ellipse_smaller_looks_right "the ellipse being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until filled_ellipse_smaller_looks_right "letting go did not leave the ellipse as it was shown"
    click 1 $rectangle_button
    wait_until rectangle_filled_is_selected "the rectangle tool did not have the style chosen with the ellipse tool"
    click 1 $ellipse_button
    click 3 $blue_swatch
    click 1 $outline_style_button
    wait_until ellipse_outline_is_selected "a click on the outline style button did not select it"
    drag 3 300 200 150 100
    wait_until filled_ellipse_then_outline_looks_right "after going back to the outline style, an outline was not drawn"
    ;;
fill)
    click 1 $rectangle_button
    drag 1 100 100 299 249
    wait_until fill_box_looks_right "a rectangle outline could not be drawn for the bucket to fill"
    click 1 $red_swatch
    click 1 $fill_button
    wait_until fill_is_selected "a click on the bucket button did not select it"
    click 1 $((200 + canvas_left)) $((170 + canvas_top))
    wait_until fill_inside_looks_right "a click with the bucket inside the box did not fill just the inside with red"
    click 3 $blue_swatch
    click 3 $((50 + canvas_left)) $((50 + canvas_top))
    wait_until fill_outside_looks_right "a right click with the bucket outside the box did not fill all around it with blue"
    xdotool key ctrl+z
    wait_until fill_inside_looks_right "Ctrl+Z did not take back the fill around the box and leave the one inside it"
    xdotool key ctrl+z
    wait_until fill_box_looks_right "a second Ctrl+Z did not take back the fill inside the box"
    ;;
layer)
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    drag 1 100 100 299 249
    wait_until layer_block_looks_right "a red block could not be drawn, or the toolbox did not show one layer"
    click 1 $layer_button
    wait_until layer_added_looks_right "a click on the layer button did not add a layer that leaves the picture as it looks"
    click 1 $blue_swatch
    drag 1 200 150 399 349
    wait_until layer_drawn_looks_right "a block drawn on the new layer did not cover the picture under it"
    click 1 $select_button
    drag 1 190 140 409 359
    drag 1 300 250 400 250
    click 1 $((600 + canvas_left)) $((450 + canvas_top))
    wait_until layer_moved_looks_right "moving the block on the new layer did not leave the picture under it whole"
    xdotool key ctrl+z
    wait_until layer_drawn_looks_right "Ctrl+Z did not take back the move on the new layer"
    xdotool key ctrl+z
    wait_until layer_added_looks_right "a second Ctrl+Z did not take back the block drawn on the new layer"
    xdotool key ctrl+z
    wait_until layer_block_looks_right "a third Ctrl+Z did not take back the new layer"
    xdotool key ctrl+y
    wait_until layer_added_looks_right "Ctrl+Y did not bring the layer back"
    ;;
layer_pick)
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    drag 1 100 100 299 249
    click 1 $layer_button
    click 1 $blue_swatch
    drag 1 200 150 399 349
    wait_until layer_drawn_looks_right "a blue block could not be drawn on a new layer over a red one"
    click 1 $second_mark_face
    wait_until layer_picked_looks_right "a click on the bottom layer's mark did not make its mark the white one"
    click 1 $black_swatch
    drag 1 250 200 449 399
    wait_until layer_under_looks_right "a block drawn with the bottom layer chosen did not go under the top layer's block"
    click 1 $top_mark_face
    wait_until layer_under_top_chosen_looks_right "a click on the top layer's mark did not make its mark the white one"
    xdotool key ctrl+z
    wait_until layer_drawn_looks_right "Ctrl+Z did not take back the block on the bottom layer while the top one was chosen"
    ;;
layer_delete)
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    drag 1 100 100 299 249
    wait_until layer_block_looks_right "a red block could not be drawn, or the delete button was not dim with one layer"
    click 1 $delete_layer_button
    click 1 $layer_button
    wait_until layer_added_looks_right "a click on the delete button with one layer did something, or a layer could not be added"
    click 1 $blue_swatch
    drag 1 200 150 399 349
    wait_until layer_drawn_looks_right "a blue block could not be drawn on a new layer over a red one"
    click 1 $delete_layer_button
    wait_until layer_block_looks_right "a click on the delete button did not take away the top layer and its block"
    xdotool key ctrl+z
    wait_until layer_drawn_looks_right "Ctrl+Z did not bring the deleted layer back with its block, as the layer drawn on"
    xdotool key ctrl+y
    wait_until layer_block_looks_right "Ctrl+Y did not delete the layer again"
    xdotool key ctrl+z
    click 1 $second_mark_face
    wait_until layer_picked_looks_right "the bottom layer could not be chosen after the top one was brought back"
    click 1 $delete_layer_button
    wait_until layer_blue_alone_looks_right "deleting the bottom layer did not leave the top one alone over the checkerboard"
    xdotool key ctrl+z
    wait_until layer_picked_looks_right "Ctrl+Z did not bring the bottom layer back under the top one, as the layer drawn on"
    ;;
layer_hide)
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    drag 1 100 100 299 249
    click 1 $layer_button
    click 1 $blue_swatch
    drag 1 200 150 399 349
    wait_until layer_drawn_looks_right "a blue block could not be drawn on a new layer over a red one"
    click 3 $top_mark_face
    wait_until layer_top_hidden_looks_right "a right click on the top layer's mark did not hide the layer and dash its mark"
    # Nothing of this is drawn: the layer drawn on is the hidden one.
    click 1 $black_swatch
    drag 1 250 200 449 399
    click 1 $fill_button
    click 1 $((50 + canvas_left)) $((50 + canvas_top))
    click 3 $top_mark_face
    wait_until layer_drawn_looks_right "a second right click did not show the layer again, or something was drawn on it while it was hidden"
    click 3 $second_mark_face
    wait_until layer_bottom_hidden_looks_right "a right click on the bottom layer's mark did not hide it and leave the top one over the checkerboard"
    # Away and back: xdotool waits a long time for a move to where the mouse already is.
    move_to 300 400
    click 3 $second_mark_face
    wait_until layer_drawn_looks_right "a second right click on the bottom layer's mark did not show it again"
    ;;
layer_move)
    click 1 $red_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    drag 1 100 100 299 249
    wait_until layer_block_looks_right "a red block could not be drawn, or the arrows were not dim with one layer"
    click 1 $layer_up_button
    click 1 $layer_down_button
    click 1 $layer_button
    click 1 $blue_swatch
    drag 1 200 150 399 349
    wait_until layer_drawn_looks_right "a blue block could not be drawn on a new layer over a red one"
    click 1 $layer_up_button
    click 1 $layer_down_button
    wait_until layer_moved_down_looks_right "a click on the down button did not put the top layer under the bottom one"
    xdotool key ctrl+z
    wait_until layer_drawn_looks_right "Ctrl+Z did not put the moved layer back on top"
    xdotool key ctrl+y
    wait_until layer_moved_down_looks_right "Ctrl+Y did not move the layer down again"
    click 1 $layer_up_button
    wait_until layer_drawn_looks_right "a click on the up button did not put the layer back on top"
    ;;
select)
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    move_to 50 50
    xdotool mousedown 1
    move_to 350 350
    wait_until select_preview_looks_right "dragging with the select tool did not show a dashed outline around the box so far"
    move_to 250 150
    wait_until select_smaller_looks_right "the outline being dragged did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 400 300
    wait_until select_smaller_looks_right "letting go did not leave the outline as it was shown"
    click 1 $((420 + canvas_left)) $((320 + canvas_top))
    wait_until select_nothing_looks_right "a click with the select tool did not drop the selection, or the picture was changed"
    drag 3 300 200 150 100
    wait_until select_second_looks_right "a second drag, with the right button, did not show a dashed outline"
    click 1 $pencil_button
    wait_until select_dropped_looks_right "choosing the pencil did not drop the selection, or the picture was changed"
    ;;
move)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    move_to 150 120
    xdotool mousedown 1
    move_to 350 270
    wait_until move_held_looks_right "dragging inside the box did not carry its pixels along and leave a blue hole"
    move_to 330 250
    wait_until move_on_looks_right "the box being moved did not follow the mouse, or left a trail"
    xdotool mouseup 1
    move_to 500 400
    wait_until move_on_looks_right "letting go did not leave the moved box as it was shown"
    drag 1 300 250 320 260
    wait_until move_again_looks_right "a second move did not carry the same pixels on, or left a second hole"
    click 1 $((520 + canvas_left)) $((420 + canvas_top))
    wait_until move_put_down_looks_right "a click outside the box did not put the moved pixels down"
    click 1 $pencil_button
    wait_until move_kept_looks_right "the moved pixels did not stay after choosing the pencil"
    ;;
delete)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    xdotool key Delete
    wait_until delete_wiped_looks_right "the Delete key did not fill the selected box with blue and drop the selection"
    drag 1 200 150 259 209
    drag 1 230 180 430 280
    wait_until delete_floating_looks_right "a box could not be marked and moved after the Delete key"
    xdotool key Delete
    wait_until delete_thrown_away_looks_right "the Delete key did not throw the moved pixels away"
    ;;
paste)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    xdotool key ctrl+c
    xdotool key ctrl+v
    wait_until paste_floating_looks_right "Ctrl+C and Ctrl+V did not paste a copy of the box in the top-left corner"
    drag 1 50 40 350 290
    wait_until paste_moved_looks_right "the pasted box could not be moved, or left a hole"
    click 1 $((600 + canvas_left)) $((50 + canvas_top))
    wait_until paste_put_down_looks_right "a click outside the pasted box did not put it down"
    click 1 $pencil_button
    xdotool key ctrl+v
    wait_until paste_again_looks_right "Ctrl+V with the pencil chosen did not paste again and choose the select tool"
    move_to 300 100
    click 1 $pencil_button
    wait_until paste_kept_looks_right "the pasted box was not put down when the pencil was chosen"
    ;;
cut)
    click 3 $blue_swatch
    click 1 $rectangle_button
    click 1 $filled_style_button
    wait_until rectangle_filled_is_selected "the filled style of the rectangle tool could not be chosen"
    drag 1 100 100 199 149
    click 1 $select_button
    wait_until select_is_selected "a click on the select button did not select it"
    drag 1 80 80 219 169
    wait_until move_marked_looks_right "a box could not be marked around a drawn block"
    xdotool key ctrl+x
    wait_until delete_wiped_looks_right "Ctrl+X did not fill the selected box with blue and drop the selection"
    xdotool key ctrl+z
    wait_until undo_move_back_looks_right "Ctrl+Z did not bring back what Ctrl+X wiped"
    xdotool key ctrl+y
    wait_until delete_wiped_looks_right "Ctrl+Y did not cut the box again"
    xdotool key ctrl+v
    wait_until cut_pasted_looks_right "Ctrl+V did not paste what Ctrl+X had cut"
    click 1 $pencil_button
    wait_until cut_kept_looks_right "the pasted box was not put down when the pencil was chosen"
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
