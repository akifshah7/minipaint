# Changelog

## 2026-12-08: end of the undo and saving round

Just after midnight, closing the work of 7 December that followed the layers round. Nothing in the program changes in this entry. The work is the four entries below: a cut as an undo step, a paste as an undo step, the limit on undo memory, and saving from the window. All the tests were run again after building everything from nothing, and `FEATURES.md` was checked against what is built.

### Where the round ends

| Before | Now |
| --- | --- |
| Ctrl+X and Ctrl+V made the program forget every undo step | Both are undo steps, and nothing forgets the steps before them |
| Ctrl+Z did nothing to a pasted block | It throws the block away while it floats, and takes it off the picture once it is put down |
| Nothing limited the memory the undo steps took | They are held to 256 MB, and the oldest drop off first |
| The picture could not be saved from the window | Ctrl+S writes it to the file the program was started with, the layers that are not hidden combined into one |

### Checked

- **All sixty tests pass** with the normal build, after building everything again from nothing, with no compiler warnings: `ctest --test-dir build`. That is twenty-four test programs and thirty-six smoke checks. One program, `save`, and four smoke checks, `undo_paste`, `save`, `save_opened` and `save_refused`, are new in this round. Nothing was failing, so nothing had to be fixed.
- **The test programs that the round touched also pass in an unoptimised build with the address and undefined-behaviour checkers**: `history`, `undo`, `layers`, `move`, `clipboard`, `delete`, `select`, `resize` and `save`, each run when its part was built.

### Changed

- `FEATURES.md`: the boxes for what the round built were ticked in their own entries and were checked again: a cut and a paste as undo steps in stage 9, the limit on undo memory in stage 3, and the file name and Ctrl+S in stage 5. Seventy-two boxes are ticked and thirty-two are not. In this entry stage 5 has two new unticked items, saving a picture that was started without a file name and a sign in the window that a save was made or failed; the items about a save that fails and about closing with unsaved changes say how things stand; and "Found while building" has a new entry about closing the window, with the entries about saving pointing at their items.

### Still open from the round

All in `FEATURES.md`, with the item each belongs to.

- **A save that fails part-way spoils the file that was there**, which is now the file the picture was opened from. The usual way out is to write the new file beside the old one and swap the two at the end. Stage 5, "A save that fails leaves the file that was there as it was".
- **Started without a file name, a picture cannot be saved.** Stage 5, "Saving a picture that was started without a file name".
- **Closing the window loses unsaved work without a word**, and the program does not keep track of whether there is any. Stage 5, "Closing with unsaved changes".
- **Nothing in the window shows that a save was made, or that it failed.** Stage 5, "A sign in the window that a save was made, or that it failed".
- **Saving over an opened file keeps its pixels and nothing else**, and a save keeps only what is seen. No item is planned.
- **Old undo steps are forgotten without a sign**, and Ctrl+Y does not bring back a pasted block that Ctrl+Z threw away. No item is planned.

## 2026-12-07: saving from the window

Later the same day as the undo limit below. Ctrl+S writes the picture to the PNG file the program was started with. Until now the writer was built and tested, but nothing in the window called it.

### Added

- **Ctrl+S saves.** The picture goes to the file named on the command line: the one it was opened from, or, for a name with no file behind it yet, a new file that the first save makes.
- **What is seen is what is written.** The layers that are not hidden are combined into one picture, each over the ones under it, exactly as the window shows them without the checkerboard. With one layer the file is that layer, pixel for pixel, see-through and half see-through pixels included.
- **Hidden layers are left out of the file**, as asked for.
- **Saving changes nothing in the program**: not the layers, not which are hidden, not the selection and not the undo steps.
- **A save that fails is reported** where the program was started from, with the reason, and the program carries on with the picture as it was: `minipaint: cannot write picture.png: Permission denied`.
- `Layers::flattened` gives the picture as one canvas, and `App::picture` the same with floating pixels in it. `App` is told its file with `set_file`. The key S is passed on with the others.

### Provisional, easy to change

Three choices that were made to get saving built. Each is in `FEATURES.md` under "Decisions needed".

- **A selection that floats is written in where it floats, and goes on floating.** The other way would be to put it down first, which would make a save change the picture and add an undo step.
- **A failed save is printed, not shown.** There is nowhere in the window to show it.
- **Started without a file name, Ctrl+S saves nothing and says so.**

### Tests

- A new test program, `save`, with eight tests: the flattened picture against what is shown, with layers hidden in every combination; Ctrl+S making and replacing a file; S without Ctrl, and Ctrl+S waiting while a mouse button is held; a file with see-through and half see-through pixels opened and saved back byte for byte; layers saved as one, with each hidden in turn and both; floating pixels saved where they float, moved and pasted, on the bottom layer and under another; and a save that fails, reported once.
- Three new smoke checks in the real window, with ImageMagick reading the file: `save` makes a new file, saves two layers as one and leaves a hidden one out; `save_opened` writes an opened picture back with what was drawn on it; `save_refused` prints why nothing was saved when there is no file, and carries on.
- There are sixty tests in all, twenty-four test programs and thirty-six smoke checks: `ctest --test-dir build`.

### Docs

- `DESIGN.md`: the "PNG" and "Layers" sections say what is saved, and that hidden layers are left out. `FEATURES.md`: "File name taken from the command line" and "Ctrl+S saves" in stage 5 are ticked; "The picture cannot be saved from the window" is gone from "Found while building" and four entries are new, below; under "Decisions needed" the question about hidden layers is gone and the three provisional choices are noted. `README.md`: saving.

### Found, not done yet

All in `FEATURES.md`.

- **Nothing in the window shows that a save was made, or that it failed.**
- **Started without a file name, a picture cannot be saved**, and there is no way to give a name once the program is running.
- **A save that fails part-way spoils the file that was there**, as before, and that can now happen from the window: the new file is written straight over the old one. Stage 5, "A save that fails leaves the file that was there as it was".
- **A save keeps only what is seen**: one layer when opened again, hidden layers left out, and a see-through file when every layer is hidden.
- **Saving over an opened file keeps its pixels and nothing else**: it is written as red, green, blue and alpha at 8 bits whatever it was, without the frames of an animated file, a colour profile or gamma, or notes.
- **The window does not respond while a large picture with grain in it is being saved.**
- **Closing the window still asks nothing**, saved or not. Stage 5, "Closing with unsaved changes".

## 2026-12-07: a limit on undo memory

Later the same day as the paste below. Now that nothing makes the program forget its undo steps, a long session would keep every one of them. The steps kept are held to 256 MB of memory, and the oldest drop off first.

### Added

- **A limit of 256 MB on the steps kept for undo.** When a new step takes them over it, the oldest steps are forgotten, as many as it takes for the rest to fit. What they did stays in the picture; Ctrl+Z just stops at the oldest step that is left.
- **The new step is always kept**, even one that is over the limit by itself. It is then the only step, until the next one pushes it out.
- **What counts**: for each step the colours and runs it holds, a deleted layer's pixels for as long as the step keeps the layer, and a little for the step itself, so that a very great many tiny steps are held to the limit too.

### Decided

- **The limit is on memory, not on the number of steps.** A step can be a few bytes or a quarter of a gigabyte, so a number of steps would either cut short a session of pencil strokes or do nothing against a few large ones.
- **256 MB**, which is what one layer of the largest canvas takes. It is one number, `History::kDefaultLimit`.
- **Only a new step forgets old ones.** Ctrl+Z and Ctrl+Y never do: an undone step takes no more than it did, and redoing it goes back to what was within the limit before.
- **Undone steps are not forgotten early.** They go when a new step is made, as before.

### Changed

- `History` adds up what its steps take, and gives each step it keeps only the memory it uses, where a step being recorded has room set aside to grow into. `App` takes the limit as a third argument, for the tests.
- Ctrl+Z on moved pixels that still float no longer goes by the number of steps to tell whether putting them down made a step: at the limit that number can stay the same or go down when a step is added.

### Measured

With the normal build, on the 640 × 480 canvas the program starts with.

| | Steps kept | Memory of the program |
| --- | --- | --- |
| 600 pastes over the whole of a busy picture, no limit | 600 | 702 MB |
| The same, with the limit | 220 | 265 MB |
| 300 000 pencil strokes 300 pixels long, with the limit | 187 454 | 269 MB |

### Tests

- The `history` test program has seven more: what the steps are counted as, the oldest forgotten at exactly the limit and one byte under it, the latest step kept whatever its size, a large step pushing out several small ones, undo and redo forgetting nothing, a deleted layer counted and let go with its step, and layers whose steps are forgotten staying in the picture.
- The `undo` test program has two more, sixty-five in all, through the app with a limit of one byte: the oldest strokes forgotten and left drawn, and Ctrl+Z on floating moved pixels at the limit.
- All fifty-six pass: `ctest --test-dir build`. The `history`, `undo`, `layers`, `move`, `clipboard`, `delete`, `select` and `resize` test programs also pass in an unoptimised build with the address and undefined-behaviour checkers.

### Docs

- `DESIGN.md`: undo is as many levels as fit in 256 MB, and the limit is gone from "Still open". `FEATURES.md`: a new ticked item in stage 3; "Nothing limits how many steps are kept" under "Found while building" is now "Old undo steps are forgotten without a sign"; the entries about layers and about a large selection say what the limit does and does not count; the stage 3 question under "Decisions needed" is down to how a step is stored. `README.md`: the limit.

### Found, not done yet

In `FEATURES.md`.

- **Nothing shows that old steps have been forgotten.** Ctrl+Z stops sooner, and that is all.
- **The limit does not go by the picture or the machine.** At the largest canvas size, one change of the whole of a busy picture, or one deleted layer, takes as much as the limit and is then the only step kept.
- **The picture itself, the floating selection and the copy are not limited**: layers still take 256 MB each at the largest size, however many there are.

## 2026-12-07: a paste is an undo step

Later the same day as the cut below. Ctrl+V no longer makes the program forget the undo steps either, so nothing does: every change to the pixels of the picture can now be taken back, in the order it was made.

### Changed

- **A paste is one undo step, made when the pasted block is put down.** Ctrl+Z then takes the block off the picture and brings back what it covered, and Ctrl+Y puts it down again. However often the block was dragged before it was put down, it is one step.
- **Ctrl+Z while the block still floats throws it away.** The block has changed nothing by then, so the picture and the steps are as they were before Ctrl+V. The next Ctrl+Z goes on to the step before.
- **The steps before a paste are kept**, a cut and a deleted layer included: after Ctrl+X, Ctrl+V and putting the block down, Ctrl+Z takes back the paste and then the cut.
- **A selection that floats when Ctrl+V is pressed is put down as a step of its own**, a moved one as its move and a pasted one as its paste. Before, it was put down for good.
- `SelectTool::drop` records where a pasted block lands, as it records a move. `App` no longer calls `History::clear`; nothing in the program does now, and it is kept with its tests.

### Decided

- **Ctrl+Z on a floating pasted block only removes it**, as asked for. It does not also take back the step before.
- **Ctrl+Y does not bring a thrown-away block back.** It was not a step. Ctrl+V pastes the copy again.
- **Ctrl+Y does nothing while a pasted block floats**, as while moved pixels float. The redo steps are kept until the block is put down, and are still there if it is thrown away instead.
- **A paste that changes nothing is not a step**: a block put down on pixels that are the same already, and one thrown away with the Delete key or Ctrl+X.

### Tests

- The `undo` test program has sixty-three tests. Seven are new: a paste put down, taken back and done again; Ctrl+Z on a floating block; Ctrl+Y while one floats; the five ways of putting a block down; a block put down over the canvas's edge; a paste that changes nothing; and a cut and its paste taken back in turn. They take the place of the one that expected a paste to forget the steps, and three others now expect the steps to be kept.
- The `layers` test program has two more, sixty-five in all: a paste on an upper layer that a new layer puts down, and a layer deleted before a paste brought back after it.
- The `move` test of putting down a pasted block expects a step that takes it off again.
- One new smoke check, `undo_paste`, does it in the real window: Ctrl+Z on a floating block, Ctrl+Z and Ctrl+Y on one that was put down, and Ctrl+Z on to the rectangle drawn before. There are fifty-six tests in all: `ctest --test-dir build`.

### Docs

- `FEATURES.md`: "A paste is one undo step" in stage 9 is ticked. Under "Found while building", the entries about a paste that cannot be taken back, undo stopping at the last paste and a deleted layer being only as safe as the undo steps are gone, and one is new, below. `README.md`: Ctrl+Z takes back a paste.

### Found, not done yet

In `FEATURES.md`.

- **Ctrl+Y does not bring back a pasted block that Ctrl+Z threw away**, and Ctrl+V pastes it in the corner again, not where it had been dragged to.
- **Nothing forgets undo steps any more**, so the entry about there being no limit on them matters a little more: a long session keeps every step.

## 2026-12-07: a cut is an undo step

Later the same day as the end of the layers round below. Ctrl+X no longer makes the program forget the undo steps: it is a step itself, and the steps before it stay within reach. A paste still forgets them.

### Changed

- **Ctrl+X is one undo step**, the same one the Delete key makes. Ctrl+Z brings back what the cut wiped, and Ctrl+Y cuts it again.
- **The steps before a cut are kept.** Ctrl+Z goes on from the cut to what was done before it, a deleted layer included.
- **A cut discards the redo steps**, as any new step does.
- **Cutting moved pixels while they float** is taken back as the Delete key's step is: Ctrl+Z puts them back where they were lifted from, and their hole is gone.
- `App`: the Delete key and Ctrl+X share one function that deletes the selection and records the step.

### Decided

- **The copy is not part of the step.** Taking a cut back leaves what it copied in place, to be pasted with Ctrl+V, and bringing the cut back does not copy again.
- **A cut that changes nothing on the canvas is not a step**, as with the Delete key: a box that already has the colour it would be filled with, and a pasted block that still floats. Both are still copied.

### Tests

- The `undo` test program has five tests of a cut in place of the two that expected the steps to be forgotten: a cut taken back and done again with the steps before it, drawing after a cut, a cut of moved pixels, a cut that changes nothing, and a cut of a pasted block.
- The `layers` test program has two more, sixty-three in all: a cut on an upper layer taken back, and a layer deleted before a cut brought back after it.
- The `clipboard` test of Ctrl+X also checks that it leaves as many undo steps as Ctrl+C and then the Delete key.
- The `cut` smoke check presses Ctrl+Z and Ctrl+Y after Ctrl+X in the real window. There are still fifty-five tests in all: `ctest --test-dir build`.

### Docs

- `FEATURES.md`: in stage 9, "A cut and a paste are undo steps" is now two items, the cut ticked and the paste not; the summary, the undo item in stage 3 and three entries under "Found while building" speak of a paste alone. `README.md`: Ctrl+Z takes back a cut.

### Found, not done yet

In `FEATURES.md`.

- **A paste still forgets the steps before it**, and that takes a cut with it when the cut is pasted straight away: after Ctrl+X and then Ctrl+V, Ctrl+Z does nothing. Stage 9, "A paste is an undo step".

## 2026-12-07: end of the layers round

Later the same day as moving a layer below. Nothing in the program changes in this entry. It closes the day's work on layers, which is the five entries below: the first step, choosing a layer, deleting one, hiding one and moving one. All the tests were run again after building everything from nothing, and `FEATURES.md` was checked against what is built.

### Where the round ends

A picture is now a stack of layers. It starts as one, and behaves exactly as before until a second is added.

| To | Do this | Ctrl+Z takes it back |
| --- | --- | --- |
| Add an empty layer on top | Click the first layer button | Yes |
| Choose the layer the tools draw on | Click its mark | No: it is not a step |
| Delete the layer drawn on | Click the second layer button | Yes, with everything on it |
| Move the layer drawn on up or down one place | Click the third or fourth layer button | Yes |
| Hide a layer, or show it again | Right click its mark | No: it is not a step |

- The layer buttons are in the toolbox below the tools, and under them is one mark for each layer, the top layer's first: white for the layer drawn on, with a dashed frame for a hidden one.
- A button that would do nothing just now has a dim icon.
- Every tool works on the layer drawn on and leaves the others alone. The eyedropper is the exception: it picks up what is seen.

### Checked

- **All fifty-five tests pass** with the normal build, after building everything again from nothing, with no compiler warnings: `ctest --test-dir build`. That is twenty-three test programs and thirty-two smoke checks; one program, `layers`, with sixty-one tests, and five smoke checks are new today. Nothing was failing, so nothing had to be fixed.
- **The twenty-three test programs also pass in an unoptimised build with the address and undefined-behaviour checkers**, and so do the five layer smoke checks with the leak check turned off (`ASAN_OPTIONS=detect_leaks=0`), as the entry for the end of the speed round explains.

### Settled

Two choices made while building were confirmed and are no longer open to change.

- **Holes are see-through on every layer but the bottom one**: the place a moved selection leaves, a delete and a cut.
- **Nothing is drawn on a hidden layer.**

### Changed

- `FEATURES.md`: every box in stage 10 that is built was ticked in its own round, and they were checked again: ten are ticked and four are not, which are reaching the marks that do not fit, merging, a fill that goes by what is seen, and a limit on layers. In this entry the summary says that adding, deleting and moving a layer are undo steps; the eyedropper item says hidden layers are left out; the toolbox item in stage 4 names the layer buttons and the marks; the entry about tools on a hidden layer says that not drawing there is settled; the entry about a short window gives the heights below which there are no marks and no layer buttons; and two entries are new, both listed below.
- `DESIGN.md`: in the "Layers" section, the two points about where a new layer goes are one, and the eyedropper, the marks and saving each say what hiding changes.

### Found, not done yet

New in this entry, and in `FEATURES.md` with the ones from the five rounds:

- **The toolbox column is nearly full.** Every tool still to come pushes the layer buttons and the marks down by a button. With the brush and the eraser of stage 4, the window as it starts would have room for 7 marks, where it has room for 15 now.
- **The eyedropper can pick up a colour that is on no layer**: where a half see-through pixel lies over another layer, it takes the mix that is seen.

The larger things still open from the rounds:

- **The picture still cannot be saved from the window**, and when it can, the file will hold the layers combined into one: PNG has no layers. Whether hidden layers are left out of the file is not decided.
- **A cut or a paste forgets the undo steps before it**, as before today. That now includes layers: one deleted before a cut or a paste cannot be brought back after it.
- **Nothing limits how many layers there are**, and at the largest canvas size each one is 256 MB.
- **A layer whose mark does not fit in the toolbox cannot be chosen or hidden.**
- **The bucket fills the whole of an empty layer**, since it goes by its own layer and not by what is seen.
- **The layer buttons have no keys.**

## 2026-12-07: moving a layer up and down

Later the same day as hiding a layer below. Two more layer buttons move the layer the tools draw on one place up or down among the others.

### Added

- **The up and down buttons.** Under the delete button: two sheets with an arrow pointing up, and the same with an arrow pointing down. A left click moves the layer the tools draw on one place up or down. It changes places with the layer that was there, so what covers what changes with it.
- **The layer stays the one drawn on**, in its new place, and its white mark moves with it. A hidden layer stays hidden.
- **A move is one undo step.** Ctrl+Z puts the two layers back and Ctrl+Y changes their places again, in turn with the other steps.
- **An arrow is dim when there is nowhere to go**: the up arrow while the layer drawn on is the top one, the down arrow while it is the bottom one, and both with one layer. A click then does nothing.
- **Tests.** The `layers` test program has ten more tests: two layers changing places, undo and redo of a move with a step on the moved layer after it, the four buttons under the mouse and when each is dim, and moving layers through the app's events. One new smoke check, `layer_move`, moves the top layer under the bottom one in the real window and back, with Ctrl+Z and Ctrl+Y between. All fifty-five run with `ctest --test-dir build`.
- **Screenshots.** `layer-moved-down` is new. The other `layer-` pictures were taken again, since the marks are two buttons further down than before.

### Decided

- **Two full-size buttons, stacked under the other two.** The four layer buttons look and stack like the tool buttons. The price is room for the marks: see "Changed".
- **One place for each click**, and only for the layer drawn on. There is no jump to the top or the bottom.
- **Moving a layer puts a selection down first**, as adding, choosing, deleting and hiding a layer do. A click on a dim arrow moves nothing and leaves the selection alone.
- **The bottom layer's rules go with the place, not the layer.** A layer moved to the bottom takes the secondary colour for holes and canvas growth from then on, and the layer that was the bottom one leaves see-through holes once it is higher up.
- **Ctrl+Z changes the same two layers back** whichever layer is drawn on by then, and that layer stays the one drawn on.
- **Only the left button moves**, and there are no keys for it, as for the other layer buttons.

### Changed

- The layer marks start 64 pixels further down, under the two new buttons. The window as it starts has room for 15 of them, where it had room for 23.
- `Toolbox`: the layer buttons are one stack of four, found and painted like the tool buttons, in place of a function for each button. `History`: a fifth kind of step, a moved layer. `Layers`: `swap_with_above`.
- `tests/smoke.sh`: the positions of the layer marks, and the two arrows among the things checked with the marks: which of them is dim.
- `DESIGN.md`: the "Layers" section covers moving a layer. `FEATURES.md`: "Changing the order of the layers" in stage 10 is ticked; under "Found while building" the entry about layers that cannot be moved is now about moving one place at a time, and the question of how a layer is moved is gone from "Decisions needed". `README.md`: the two buttons.

### Found, not done yet

Both are in `FEATURES.md`.

- **A layer moves one place at a time**, with one click and one undo step for each place.
- **Fewer marks fit.** With four layer buttons above them, the window as it starts shows 15 marks, and a layer whose mark does not fit cannot be chosen or hidden. Stage 10, "Reaching the marks that do not fit in the toolbox".

## 2026-12-07: hiding a layer

Later the same day as deleting a layer below. A right click on a layer's mark hides the layer, and another shows it again.

### Added

- **A right click on a mark hides its layer.** The layer is left out of what the window shows, so the layers under it show whole. Everything on it is kept, and so is its place among the layers. A second right click shows it again. Any layer can be hidden, the one drawn on included, and any number of them: with all of them hidden the canvas shows the checkerboard.
- **A hidden layer's mark has a dashed frame.** The face is as before: white for the layer drawn on, grey for the others.
- **Tests.** The `layers` test program has eight more tests: what is seen with layers hidden, a hidden layer through a delete and its undo, the dashed mark, and hiding and showing through the app's events, with every tool tried on a hidden layer. One new smoke check, `layer_hide`, hides the top layer and then the bottom one in the real window, tries to draw on the hidden one, and shows each again. All fifty-four run with `ctest --test-dir build`.
- **Screenshots.** `layer-top-hidden`, `layer-bottom-hidden` and `layer-hidden-zoom`.

### Decided

- **Right click on the mark**, as suggested. A left click still chooses the layer, and the middle button does nothing.
- **Nothing is drawn on a hidden layer.** While the layer drawn on is hidden, a press on the canvas does nothing with any tool that changes the picture, and Ctrl+V pastes nothing. What they did could not be seen, and would be found only when the layer is shown again. The other way to go, drawing unseen, is a change of one condition.
- **The eyedropper still works**, and picks up what is seen: hidden layers are left out.
- **Hiding is not an undo step**, as choosing a layer is not, and keeps the steps that can be redone.
- **Hiding the layer drawn on puts a selection down first**, so nothing stays selected on a layer that cannot be seen. Hiding another layer leaves the selection alone.
- **A deleted layer comes back as it was**, hidden if it was hidden. A new layer is never hidden.
- **Ctrl+Z and Ctrl+Y still reach a hidden layer.** They work through the steps in order, and skipping those on hidden layers would leave the others out of order. A resize of the canvas changes hidden layers too.
- **Deleting works on a hidden layer**: the delete button deletes the layer drawn on whether it shows or not.

### Changed

- `Layers` holds, for each layer, whether it is hidden, and leaves hidden layers out of what is seen. A layer taken out of the picture and put back takes that with it.
- `Toolbox::paint` is given the layers themselves instead of their number and the one drawn on.
- `tests/smoke.sh`: the checks of the layer marks also look at a spot on each mark's frame that is a gap when the layer is hidden.
- `DESIGN.md`: the "Layers" section covers hiding. `FEATURES.md`: "Hiding a layer and showing it again" in stage 10 is ticked; three new entries under "Found while building" and one new question under "Decisions needed". `README.md`: the right click.

### Found, not done yet

All of these are in `FEATURES.md`.

- **The tools do nothing on a hidden layer, and nothing says why**, apart from the mark: white, with a dashed frame.
- **The dashed frame is hard to make out** on a mark 6 pixels high.
- **Whether a save leaves hidden layers out of the file** is not decided. Nothing saves yet.
- **In the smoke checks, two clicks in a row on the same spot take fifteen seconds**: `xdotool` waits for the mouse to arrive where it already is. The new check moves the mouse away between them.

## 2026-12-07: deleting a layer

Later the same day as choosing a layer below. A second layer button deletes the layer the tools draw on, and Ctrl+Z brings it back.

### Added

- **The delete button.** Under the button that adds a layer: the same two sheets with a minus sign. A left click deletes the layer the tools draw on, with everything on it. The layers above it lie one place lower afterwards, and the marks under the buttons are one fewer.
- **Ctrl+Z brings the layer back**, in its place among the others and with everything on it, and Ctrl+Y deletes it again. A delete is one undo step, in turn with strokes, shapes and the other steps.
- **The last layer cannot be deleted.** While the picture has one layer the button's icon is dim, and a click on it does nothing.
- **Tests.** The `layers` test program has eleven more tests: taking a layer out and putting it back, undo and redo of a delete with steps on other layers before and after it, the button under the mouse and its dim icon, and deleting the top, a middle and the bottom layer through the app's events. One new smoke check, `layer_delete`, deletes the top layer and then the bottom one in the real window and brings each back with Ctrl+Z. All fifty-three run with `ctest --test-dir build`.
- **Screenshots.** `layer-bottom-deleted` is new. The other `layer-` pictures were taken again, since the marks are one button further down than before.

### Decided

- **After a delete the tools draw on the layer that was under the deleted one.** When the bottom layer is deleted, there is none under it, and they draw on the one that was above it.
- **The bottom layer can be deleted like any other.** The layer above it becomes the bottom one. Where that layer is see-through the checkerboard shows, and from then on it takes the secondary colour for holes and for canvas growth, as the bottom layer always does.
- **Ctrl+Z makes the layer it brings back the one drawn on again**, unless another layer has been chosen since the delete: then that one stays chosen.
- **Deleting a layer puts a selection down first**, on the layer it was made on, as adding and choosing a layer do. A moved selection therefore goes with its layer: one Ctrl+Z brings the layer back with the pixels where they were moved to, and a second one takes the move back.
- **A dim icon means the button would do nothing.** The toolbox had no such look before. It is the icon in mid grey instead of black, on the usual face.
- **Only the left button deletes**, and there is no key for it, as for adding a layer.

### Changed

- The layer marks start 32 pixels further down, under the new button. The window as it starts has room for 23 of them, where it had room for 27.
- `History`: a fourth kind of step, a deleted layer, which holds the layer while it is out of the picture. `Layers`: `remove` and `insert`, which keep the same layer as the one drawn on while the others change places.
- In `Toolbox` and the tests, the button that adds a layer is now named for what it does, to tell it from the new one.
- `tests/smoke.sh`: the positions of the layer marks, and the delete button's icon among the things checked with the marks: dim with one layer, black with two.
- `DESIGN.md`: the "Layers" section covers deleting a layer, undoing that, and what the bottom layer is once the first one is gone. `FEATURES.md`: "Taking a layer away" in stage 10 is ticked, as "Deleting the layer the tools draw on"; under "Found while building" the entry about layers that cannot be taken away is now about hiding and reordering, and two entries are new. `README.md`: the delete button.

### Found, not done yet

Both are in `FEATURES.md`.

- **Only the layer drawn on can be deleted**: another layer's mark has to be clicked first.
- **A deleted layer is only as safe as the undo steps.** A cut or a paste forgets the steps before it, and a layer deleted before one cannot be brought back afterwards.

## 2026-12-07: choosing a layer

Later the same day as the first step of layers below. A click on a layer's mark in the toolbox now makes that layer the one the tools draw on, so a layer with others on top of it can be drawn on again.

### Added

- **A click on a mark chooses its layer.** A left click on one of the flat marks under the layer button makes its layer the one the tools draw on. The white face moves to that mark. The picture does not change.
- **Drawing on a lower layer goes under the layers above it.** What is drawn shows where they are see-through and is hidden where they are not. The preview of a line, rectangle or ellipse and a selection being moved are shown the same way, in their place among the layers.
- **Tests.** The `layers` test program has eleven more tests: the layer drawn on among three, the marks under the mouse, and choosing a layer through the app's events, with drawing, previews, undo and redo, the selection and the hole of a delete or a move. One new smoke check, `layer_pick`, chooses the bottom layer in the real window, draws a block that goes under the top layer's block, chooses the top layer again and takes the block back with Ctrl+Z. All fifty-two run with `ctest --test-dir build`.
- **Screenshots.** `layer-lower-chosen` and `layer-lower-chosen-zoom`.

### Decided

- **Holes are see-through on every layer but the bottom one.** The entry below left this open to change; it is now settled.
- **Choosing a layer is not an undo step**, as choosing a tool is not. It keeps the steps that can be redone.
- **Ctrl+Z and Ctrl+Y work on each step's own layer**, whichever layer is chosen, and leave the choice alone. The one exception: when the layer being drawn on is itself taken back, the layer that was drawn on before it was added is chosen again. A layer brought back with Ctrl+Y is the one drawn on, as when it was first added.
- **A new layer still goes on top of all the others**, whichever layer is being drawn on, and becomes the one drawn on.
- **Choosing another layer puts the selection down first**, on the layer it was made on, as choosing a tool does. A click on the mark of the layer already drawn on does nothing, and leaves a selection as it is.
- **Only the left button chooses**, and only on a mark itself: the two rows between marks belong to neither, as with the gaps between buttons.
- **The marks keep their size**: 28 by 6 pixels. That is small to click; it was left alone because the look was not what was asked about.

### Changed

- `Layers` keeps which layer is drawn on, instead of that always being the top one, and shows a pixel in that layer's place among the others (`shown_with`), instead of over the layers under the top one (`below_active`, which is gone).
- `DESIGN.md`: the "Layers" section says how a layer is chosen, that choosing is not an undo step, and that a lower layer's drawing can be hidden. `FEATURES.md`: "Choosing which layer the tools draw on" in stage 10 is ticked, and a new unticked item covers marks that do not fit; under "Found while building" the entry about drawing only on the top layer is replaced by four about what is still missing. `README.md`: clicking a mark.

### Found, not done yet

All of these are in `FEATURES.md`.

- **Drawing on a lower layer can show nothing**, where the layers above it are opaque. Nothing but the white mark says why, and a layer cannot be hidden yet.
- **The lowest layers cannot be chosen in a short window**: marks that do not fit are left out. The window as it starts has room for 27.
- **The marks are small to click.**

## 2026-12-07: layers, first step

Later the same day as the end of the speed round below. The picture can now have more than one layer. A button in the toolbox lays a new, empty layer over the picture, and the tools draw on that layer and leave what is under it alone. That is all of it so far: only the top layer can be drawn on, and a layer goes away again only with Ctrl+Z.

### Added

- **The layer button.** Below the tools and the place of the style buttons, under a dividing line of its own: two sheets and a plus sign. A left click puts a new, fully see-through layer on top of the picture. The picture looks the same afterwards, since there is nothing on the new layer yet.
- **The tools draw on the new layer.** Pencil, line, rectangle, ellipse, bucket, select, move, delete, copy, cut and paste all work on the top layer, and the layers under it are not touched. Where the top layer is see-through, what is under it shows.
- **A mark for each layer.** Under the layer button is one flat mark for each layer, the top layer's first. The mark of the layer the tools draw on has a white face, like the current tool's button, and the others are grey. Marks that do not fit above the palette strip are left out, the lowest layers' first.
- **One layer, one step.** Ctrl+Z takes a new layer back and Ctrl+Y brings it back, in turn with strokes, shapes and the other steps. What was drawn on the layer is taken back before the layer is, since it was drawn later.
- **`Layers`** in `src/core/layers.h` is the picture: canvases of one size on top of each other, and the colour seen at a position. **`over`** in `src/core/colour.h` is one colour seen over another. `History` now works on the layers: a step is pixels changed on one layer, a new size for all of them, or a layer added.
- **Tests.** One new test program, `layers`: one colour over another, the stack of layers, undo and redo across layers and of a resize, the button and the marks in the toolbox, and then each tool on a second layer through the app's events. One new smoke check, `layer`, adds a layer in the real window, draws a block on it over a block of the picture, moves it away and takes it all back with Ctrl+Z. All fifty-one run with `ctest --test-dir build`.
- **Screenshots.** `layer-added`, `layer-drawn-over`, `layer-move-dragging`, `layer-moved-away`, and `layer-toolbox-zoom` for the button and the marks.

### Decided

These were not asked for one by one; they are what adding a layer and drawing on it needed an answer to. Each is a few lines and can be changed.

- **The button is in the toolbox, and there is no key.** The keys for the tools are not settled either, so the layer button did not take one.
- **Tools still replace pixels and never blend**, each on its own layer. Drawing with the transparent swatch on an upper layer rubs out what is on that layer, and the picture under it shows again.
- **Taking pixels away from an upper layer leaves it see-through**, not the secondary colour: the hole left by moving a selection, the Delete key and Ctrl+X. With the secondary colour, moving a block on an upper layer would leave a white box over the picture. On the bottom layer nothing changes: the secondary colour, as before.
- **A resize changes every layer.** New area takes the secondary colour on the bottom layer and is see-through on the others. It is one undo step, which brings back what was cropped off each layer.
- **The eyedropper picks up what is seen**, all layers taken together. On an empty layer it would otherwise only ever pick up "transparent". Where a half see-through pixel lies over another layer, that is a mix of the two that is on neither layer.
- **The bucket goes by its own layer**, as the other tools do. On an empty layer one click fills the whole layer, whatever is drawn on the picture under it.
- **Copy and cut take the box from the layer being drawn on**, not from the picture as seen, and a paste lands on that layer.
- **A selection belongs to its layer.** Adding a layer puts a moved or pasted selection down first, on the layer it was on, as choosing a tool does. Taking a layer back with Ctrl+Z drops a box marked on it.
- **A picture with one layer behaves exactly as before**, pixel for pixel. A pixel is shown blended over the layers under it only where there are any.
- **PNG has no layers.** Nothing in the window saves yet. When it does, the file will hold the layers combined into one picture, as it is seen.

### Changed

- `Canvas` can start in a colour other than white, for a see-through layer.
- `App::canvas()` is now the layer the tools draw on, which is the whole picture while there is one layer. `App::layers()` gives all of them.
- `tests/test_history.cpp`: the history is given layers instead of one canvas. `tests/test_toolbox.cpp`: the check that nothing is painted below the tools, while a tool without styles is chosen, now stops at the layer button's dividing line.
- `DESIGN.md`: a new section, "Layers"; "One flat bitmap. No layers" under "What is in" is gone; the notes on canvas growth, the eyedropper and the display under "Transparency" say what layers change. `FEATURES.md`: a new stage 10, with what is built ticked and the usual next steps unticked; the Ctrl+S item says a save has to combine the layers; six new entries under "Found while building" and three under "Decisions needed". `README.md`: the layer button, and a new layer among the things Ctrl+Z takes back.

### Found, not done yet

All of these are in `FEATURES.md`.

- **Only the top layer can be drawn on**, and a layer cannot be taken away, hidden or moved in the order.
- **The bucket fills a whole empty layer**, where one might expect it to stop at the shapes of the picture under it.
- **Nothing limits how many layers there are.** At the largest canvas size each one is 256 MB.
- **The layer button has no key.**
- **The marks do not show what is on a layer**, and a click on one does nothing.

## 2026-12-07: end of the speed round

Later the same day as the faster PNG saving below. Nothing in the program changes in this entry. It closes the round about speed on big pictures, which is the four entries below: the optimised build, the flood fill, the faster undo recording and the faster PNG saving. All the tests were run again, `FEATURES.md` was brought up to date, and opening was timed so that what is still slow is written down with numbers.

### Where the round ends

Each time is from the entry that measured it, on this machine with the optimised build.

| On a blank canvas | At the start of the round | Now |
| --- | --- | --- |
| Filled rectangle over the whole of 4000 × 4000 | 2.1 s | 0.012 s |
| Fill with the bucket over the whole of 4000 × 4000 | there was no bucket; 0.23 s when it was first built | 0.013 s |
| 8192 × 8192 to the bytes of a PNG file | 13 s | 0.066 s |
| Those bytes back to a canvas | 4.9 s | 1.6 s, from the optimised build alone |

### Checked

- **All forty-nine tests pass** with the normal build, after building everything again from nothing: `ctest --test-dir build`. Nothing was failing, so nothing had to be fixed.
- **The twenty-two test programs also pass in an unoptimised build with the address and undefined-behaviour checkers.** In that build the smoke checks that open a window fail, every one for the same reason: when the program quits, the leak checker reports 1032 bytes that the D-Bus library kept after SDL started it. None of it is minipaint's memory. With the leak check turned off (`ASAN_OPTIONS=detect_leaks=0`) all twenty-seven smoke checks pass in that build too. The normal build has no checkers and is not affected.

### Decided

- **The compressor keeps looking as hard as it does.** It tries up to 128 earlier places for every byte. Fewer would save a picture with grain in it faster and make its file a few per cent larger; that is left as it is for now.

### Changed

- `FEATURES.md`: the one entry under "Found while building" about very large pictures is now three, one for each thing that is still slow, each with its numbers: opening, saving a picture with grain in it, and a fill of an area in very many short pieces. The boxes for the flood fill and the optimised build were ticked in their own rounds; no other box has become true since.

### Measured

Opening had only been timed once, for the largest blank canvas. Each time here is the middle of three to nine runs, from the bytes of the file to the canvas, with every pixel compared afterwards.

| Picture | Open | Of which decompressing |
| --- | --- | --- |
| Blank, 640 × 480 | 7 ms | 3.5 ms |
| Blank, 4000 × 4000 | 376 ms | 187 ms |
| Blank, 8192 × 8192 | 1610 ms | 969 ms |
| Smooth colour with grain in the low three bits, 2048 × 2048 | 191 ms | 103 ms |

- The rest of each time is undoing the row filters and putting the pixels on the canvas.
- Opening the largest blank canvas now takes over twenty times as long as saving it.

### Found, not done yet

All three are in `FEATURES.md` under "Found while building", and no item is planned for any of them yet.

- **Opening a very large picture takes over a second:** 1.6 seconds for the largest blank canvas, and about 3 for a picture of that size with grain in it, going by the 2048 × 2048 one.
- **A picture with grain in it saves slowly:** 4.7 seconds at 2048 × 2048, over a minute at the largest size.
- **A fill of an area in very many short pieces** takes up to 0.44 seconds at 4000 × 4000, for a comb of teeth one pixel wide.

## 2026-12-07: faster PNG saving

Later the same day as the faster undo recording below. Turning the largest blank canvas, 8192 × 8192, into a PNG file took about 2 seconds and now takes about 0.07. A flat drawing of that size with shapes all over it went from 3.5 seconds to 0.55. Every file comes out exactly as before, byte for byte: nothing was traded for the speed. A picture with grain in it, such as a photograph, saves no faster.

### Changed

- **A row that repeats the one above is not tried against the filters.** It is known to come out as all zeros, with filter 2, or with filter 0 when the row itself is all zeros, which is what trying all five would have picked. In a blank canvas that is every row but the first.
- **Rows are read where they are.** A canvas row is already four bytes a pixel in the file's order, so the writer filters it straight from the canvas, with `Canvas::row`, and no longer copies it out a pixel at a time.
- **The filters are quicker.** Each has a loop of its own with no choice inside it. The last and slowest, the one that goes by left, above and above-left, works in 16-bit numbers, and the sum that says how well a filter fits is added up in blocks of 256 bytes.
- **The compressor goes through a stretch of one byte without looking at each place.** In a long stretch, such as the zeros a flat part of a picture becomes, it always found the same thing: the longest copy there is, from one byte back, over and over. It now writes those copies one after another and notes afterwards what it would have noted on the way. Inside any other copy from one byte back it also notes the places in one go.
- **`Deflater::write_repeated`** takes "this byte, so many times" in place of the bytes, and **`adler32_repeated`** works out their checksum from the count alone. The PNG writer uses them for the rows of zeros.
- **Looking for how long a copy is** goes eight bytes at a time.
- **The compressor's buffer** is 512 KB, four times what it was, so that what it keeps is moved a quarter as often.
- **Tests.** In `deflate`: stretches of every length around 258 bytes and its multiples, with echoes after them that are only compressed right if every place in the stretch was noted, cut up in twenty ways; `write_repeated` against `write`; and the streams for three such inputs pinned by size and CRC to what the compressor wrote before this change. In `inflate`: the same kinds of stretches come back as they were. In `checksum`: `adler32_repeated` against `adler32`, and counts up to the largest there is. In `png`: which filter rows that repeat the one above get. All forty-nine pass, and the core and app tests also pass built with the address and undefined-behaviour checkers.

### Checked

- **The files are the same as before.** The compressor and the PNG writer were run side by side with the ones in the last commit on 9,700 made-up inputs of about 4 GB in all and 9,700 made-up pictures: stretches of every length, noise, copies, rows that repeat and rows that do not, written whole, in uneven pieces and as repeats. Every stream and every file matched byte for byte. Deliberate mistakes in each of the short cuts were caught by this, and are caught by the tests that stay.

### Measured

Each is the middle of three to fifteen runs on this machine, with the optimised build, from canvas to the bytes of the file. "Before" is the faster undo recording round below. The files have the same size before and after.

| Picture | Before | Now | File |
| --- | --- | --- | --- |
| Blank, 8192 × 8192 | 2015 ms | 66 ms | 268 KB |
| Blank, 4000 × 4000 | 482 ms | 20 ms | 70 KB |
| Blank, 640 × 640 | 14 ms | 2.5 ms | 3 KB |
| All transparent, 2048 × 2048 | 100 ms | 4 ms | 16 KB |
| 300 boxes, outlines and diagonals in six colours, 8192 × 8192 | 3525 ms | 549 ms | 417 KB |
| The same kind, 2048 × 2048 | 222 ms | 43 ms | 48 KB |
| Smooth colour gradient, 2048 × 2048 | 270 ms | 112 ms | 101 KB |
| Smooth colour with grain in the low three bits, 2048 × 2048 | 4742 ms | 4702 ms | 7.4 MB |
| Noise in every colour byte, 2048 × 2048 | 2988 ms | 2588 ms | 12.1 MB |

- A real save of the largest blank canvas to a file with `save_png` takes 64 ms, and the file reads back with every pixel white.
- Of the 66 ms, about 40 is reading the 256 MB of pixels once to see that each row repeats the one above.
- For scale, zlib at its usual setting takes 2.7 seconds on the grainy picture's filtered bytes and makes a file of the same size as ours. zlib is used for nothing in the program; it was only run beside it.

### Found, not done yet

- **A picture with grain saves as slowly as before.** Nearly all the time is the compressor trying up to 128 earlier places for every byte and finding little. Trying 32 saves the grainy picture in 1.7 seconds and makes its file 2.6% larger; trying 8 takes 0.7 seconds and 7% more. A flat drawing's file hardly changes either way. That trades size for time, so it is left to be decided. In `FEATURES.md` under "Found while building".
- **Opening is untouched:** about 1.5 seconds for the largest blank canvas.
- The `deflate` test program takes about 4 seconds now, and about 15 built with the checkers. Most of it is the case that cuts the input up, which has more inputs and more ways of cutting than it had.

## 2026-12-07: faster undo recording

Later the same day as the flood fill below. Filling the whole of a blank 4000 × 4000 canvas with the bucket took 0.23 seconds, nearly all of it spent remembering each pixel for undo. It now takes about 0.013 seconds, and what it remembers takes about 40 KB instead of 64 MB. Filled rectangles and ellipses, the Delete key and the hole a moved selection leaves are recorded the same way and gain as much. Nothing changes in what any of them draws or in what Ctrl+Z and Ctrl+Y do.

### Changed

- **A step can set a run of a row at once.** `Step::set_run` sets a stretch of one row to one colour and `Step::set_stretch` sets a pixel and everything of its colour after it on the row. Both leave the canvas, undo, redo and `empty` exactly as setting the same pixels one by one would.
- **A flat stretch is remembered as one colour.** Where four or more pixels in a row had the same colour and are set to one colour, the step keeps that colour once, not once a pixel. Undo and redo put such a stretch back in one go. Pixels that differ from their neighbours are kept one by one, as before, and so is everything set with `Step::set`.
- **The canvas hands out its rows.** `Canvas::row` gives the pixels of a row directly, with nothing checked, for code that has already made sure where it is. The steps, undo and redo, and the fill use it in place of one checked call for each pixel.
- **Looking along a row goes sixteen pixels at a time.** `count_leading` in `src/core/colour.h` counts how far a colour goes on; the fill and the steps use it.
- **The fill** finds and sets each stretch in one pass over it, with `set_stretch`.
- **Filled rectangles and ellipses, the Delete key and the hole of a moved selection** set their rows with `set_run`. Outlines, lines, the pencil and the landing of a moved selection still set single pixels; those are a little faster too, by way of `Canvas::row`.
- **Tests.** Seven new cases in the `history` test program: runs cut off at the canvas edges with lengths up to the largest number there is, runs over flat and busy rows, how many colours a step holds, runs and single pixels over each other, and 2000 random steps made of runs, stretches and single pixels compared with the same changes made pixel by pixel, undo and redo included. Two new cases in `canvas`, for `count_leading` at every length up to 70 and for `Canvas::row`. The tests that were there pass unchanged, and the core and app tests also pass built with the address and undefined-behaviour checkers. All forty-nine run with `ctest --test-dir build`.
- `FEATURES.md`: the two entries under "Found while building" about very large pictures and about undo memory give the new times and sizes, and the note on how a step is stored mentions the flat stretch.

### Measured

Each is the middle of nine runs on this machine, with the optimised build, through the app's events with no window. "Before" is the flood fill round below.

| Whole of a blank 4000 × 4000 canvas | Before | Now |
| --- | --- | --- |
| Fill with the bucket | 230 ms | 13 ms |
| Ctrl+Z of the fill | 66 ms | 8 ms |
| Ctrl+Y of it | 64 ms | 8 ms |
| Filled rectangle, when the button comes up | 195 ms | 12 ms |
| Ctrl+Z of the rectangle | 65 ms | 8 ms |
| What the fill's step holds for undo | 64 MB of colours | 16 KB of colours, 24 KB of runs |

- A filled ellipse and a delete over the same canvas also take 12 to 13 ms now, and 7 to 8 to undo; they were not timed before.
- The whole of a blank 8192 × 8192 canvas fills in 53 ms and comes back in 31.
- 13 ms is close to what the machine can do with one core: reading 64 MB of pixels once to see that they are the old colour and writing them once takes about 12 ms here by itself.
- Fills of awkward 4000 × 4000 pictures, where the area is in very many short pieces, timed once or twice each: a dot on every other pixel of every other row 0.36 seconds before and about 0.21 now, level stripes with one gap each 0.18 and 0.04, 30% of the pixels black at random 0.49 and about 0.35, and a comb of one-pixel teeth 0.44 and about 0.44. In the comb the fill runs down columns one pixel wide, a new row for each pixel, and there is nothing flat to gain from.

### Found, not done yet

- The comb above is as slow as it was. Nothing is planned for it.
- Saving and opening are untouched: about 2 seconds and 1.6 for the largest blank canvas. They are in `FEATURES.md` under "Found while building".
- A step over a busy picture still holds one colour a pixel, and nothing limits how many steps are kept. Also in `FEATURES.md`.

## 2026-12-07: flood fill

Later the same day as the optimised build below. The toolbox has a seventh tool, the bucket: a click fills the area of one colour under the mouse. Filling the whole of a blank 4000 × 4000 canvas takes about 0.23 seconds.

### Added

- **The bucket.** The last button in the toolbox. A click on the canvas fills the area under the mouse with the primary colour, and a right click fills it with the secondary colour.
- **The area** is the clicked pixel and every pixel of exactly its colour, alpha included, that is joined to it left, right, up or down. The fill stops wherever another colour begins, and goes through a gap of one pixel. It covers the whole area, the part of a large canvas that is off screen included.
- **One fill, one step.** Ctrl+Z takes a fill back and Ctrl+Y does it again, in turn with strokes, shapes and the other steps.
- **Transparent** fills like any other colour, and a transparent area can be filled.
- **`flood_fill`** in `src/core/draw.h` does the fill and hands back the undo step. It works along rows: each unbroken run of the old colour is filled left to right, and the rows above and below are then searched only where the run touches them.
- **Tests.** One new test program, `fill`: areas closed off by an outline, a gap, corners, colours one apart in a single channel, shapes the fill has to turn back in, and 3000 scattered pictures compared with a fill done one pixel at a time; then the bucket through the app's events, undo and redo included. One new smoke check, `fill`, fills inside and around a rectangle in the real window and takes both fills back with Ctrl+Z. All forty-nine run with `ctest --test-dir build`.
- **Screenshots.** `fill-inside-box` and `fill-around-shapes`.

### Decided

- **Corners do not join**, as in Paint: a diagonal line one pixel wide holds a fill in, and each square of a checkerboard is an area of its own.
- **The match is exact.** A pixel one step away in any one channel is another colour. There is no tolerance setting.
- **The fill is done when the button goes down.** Dragging and letting go add nothing, and the other button waits until the first is up, as with every tool.
- **Filling an area with the colour it already has** changes nothing, is not a step and keeps the redo steps.
- **The bucket goes last in the toolbox**, after the select tool. The two style buttons of the rectangle and the ellipse are one button further down than before.
- Choosing the bucket puts a moved or pasted selection down first, as choosing any tool does, so a fill never runs under a floating selection.
- After a pick with the eyedropper, the bucket is handed back to like any other tool.

### Changed

- `tests/smoke.sh`: the positions of the style buttons, which moved down, and the bucket's button among those checked for the white face of the current tool.
- `README.md`: the bucket, and a fill among the things Ctrl+Z takes back. `DESIGN.md`: what joins an area. `FEATURES.md`: "Flood fill, comparing all four channels" in stage 4 is ticked; the summary, the tool model item and the toolbox item name the bucket; two entries under "Found while building" mention the fill.

### Measured

Each is the middle of several runs on this machine, with the optimised build and no window.

- **Blank 4000 × 4000 canvas, one click:** 0.23 seconds to fill all 16 million pixels, 0.07 to undo and 0.07 to redo. A filled rectangle over the same canvas takes 0.2, so about 0.03 seconds is the fill finding its way and the rest is setting each pixel and remembering it for undo.
- **Blank 640 × 640 canvas:** 5 ms.
- **Awkward 4000 × 4000 pictures**, where the area is broken into very many short runs: 0.18 to 0.49 seconds. These were a dot on every other pixel of every other row, a comb of one-pixel teeth, level stripes with one gap each, and 30% of the pixels black at random.

### Found, not done yet

- Most of a large fill's time goes on remembering each pixel for undo, one at a time. A filled shape pays the same. It is in `FEATURES.md` under "Found while building", in the entry about very large pictures.
- A fill keeps one colour for undo for every pixel it changed: 64 MB for the whole of a 4000 × 4000 canvas. This is the unlimited undo memory already listed in `FEATURES.md`.
- The bucket has no key; none of the tools has one yet.

## 2026-12-07: optimised build

Later the same day as the bug fixing below, and the first step of making the program faster on big pictures. The build is now optimised unless a build type is asked for. Whole-canvas work is about ten times faster, saving about six times and opening about three times. No code in `src` changed.

### Changed

- **`CMakeLists.txt` asks for an optimised build.** With no build type given, the type is set to CMake's `Release`, which is `-O3 -DNDEBUG` with g++. `cmake -S . -B build -G Ninja` is still the whole command.
- **A build folder made before this switches over** the next time it is configured, since its build type was empty. A folder configured with a build type keeps it.
- **`-DCMAKE_BUILD_TYPE=Debug`** on the configure line gives the build as it was, with no optimisation, plus debug information.
- `README.md`: one line on the above. `FEATURES.md`: "The build is optimised unless asked otherwise" in stage 5 is ticked, and the entry under "Found while building" about slow saving and opening now gives the times that are left.

### Decided

- `Release` rather than `-O2` written into the file: it is what CMake users expect, and the other build types keep working.
- `-DNDEBUG` changes nothing today. The code has no `assert`, and the tests use their own check macro, which does not look at it.

### Measured

Each is the middle of several runs on this machine, through the app's events or the PNG functions, with no window and no file. "Before" is a `Debug` build of the same code.

| | Before | Now |
| --- | --- | --- |
| Filled rectangle over a whole 4000 × 4000 canvas, drawn when the button comes up | 2.1 s | 0.2 s |
| Ctrl+Z of that rectangle | 0.33 s | 0.07 s |
| Ctrl+Y of it | 0.32 s | 0.07 s |
| Painting the 800 × 600 window | 11 ms | 3 ms |
| Blank 640 × 480 canvas to PNG bytes | 63 ms | 10 ms |
| Those bytes back to a canvas | 22 ms | 7 ms |
| Blank 8192 × 8192 canvas to PNG bytes | 13 s | 2.1 s |
| Those bytes back to a canvas | 4.9 s | 1.6 s |

- All forty-seven tests pass in the optimised build, as they did in the unoptimised one before the change, the twenty-six smoke checks in the real window included. The optimised build compiles with no warnings.

### Found, not done yet

- The times in the "Now" column are what is left to work on. They are in `FEATURES.md` under "Found while building"; no item is planned for them yet.
- There is no flood fill to time. It is still unticked in stage 4, so the filled rectangle stands in for it above; a flood fill has more to do for each pixel and will take longer.

## 2026-12-07: first round of bug fixing

Later the same day as undo and redo below. No new features from here on: four things were reported from using the program, and each was reproduced, or tried, before any code was touched. One was a bug and is fixed: after the Delete key, Ctrl+Z did nothing at all. Two were not faults in the program, and one could not be reproduced and waits for the file it was seen with.

### Fixed

- **Ctrl+Z after Delete.** Deleting the selection with the Delete key made the program forget every undo step, so neither the delete nor the strokes drawn before it could be taken back. A delete is now an undo step like the others: Ctrl+Z brings back what was wiped from the selected box, pressed again it goes on to the steps from before the delete, and Ctrl+Y deletes again.
- **Delete on moved pixels.** When the selection had been moved and still floated, the Delete key threw its pixels away for good. Ctrl+Z now puts them back where they were lifted from and closes the hole, as it does for a move.

### Decided

- A delete is one step: for a box that was not moved, the pixels the fill changed; for moved pixels that were thrown away, the hole they left. The move that came before the Delete key is not a step of its own, so one Ctrl+Z takes back both.
- Taking back a delete does not mark the box again, as taking back a move does not.
- A delete that changes no pixel, such as a white box wiped to white, is not a step and keeps the redo steps. One that changes any discards them, as drawing does.
- Throwing away a pasted block with the Delete key is not a step: the block was never on the canvas. The paste before it has already forgotten the steps.
- Redoing a delete of moved pixels makes the hole again in the colour it had, whatever the secondary colour is by then.
- Ctrl+X and Ctrl+V are left as they were. They still forget the steps, and come next.

### Looked into, nothing to fix

- **An ellipse dragged from bottom-right to top-left looked a pixel off against the same box dragged the other way.** Not reproduced. With the same two corner pixels the ellipse is identical whichever corner the drag starts from: in the real window for six boxes, outline and filled, and again for six drawn with hand-like drags and Ctrl+Z between; and through the app's events for every box from 1 × 1 to 24 × 24 from all four corners, and for 700 more with the preview compared as well. The shape tool keeps only the two corners, and the ellipse sorts them before it chooses a pixel. Two drags by hand rarely end on the same pixel: one column's difference at a corner moves 120 of the 464 outline pixels of a 200 × 120 ellipse.
- **A selection dragged half off the left edge, let go and dragged back had lost the half that was outside.** Not reproduced when the second drag starts on the part of the box that still shows: the box came back whole in the real window, wherever the button was let go, and in 4000 random versions through the app's events. What happened was a click on the toolbox, where the mouse ends up after such a drag: it chooses a tool, which puts the selection down, and the overhang is cropped off. Ctrl+Z brings the pixels back whole.

### Reported, not reproduced yet

- **A PNG icon with a transparent background opened with the see-through parts solid black.** Every see-through file that could be made here opens with those parts shown over the checkerboard: seven icon-like files in the real window, as RGBA, palette and greyscale with alpha, and 720 files in those formats whose pixels were compared with what ImageMagick reads. Black on screen means the canvas holds opaque black, which a file with no alpha and a black background would give. The icon itself is needed to say more. Note that see-through parts are shown over a checkerboard, as `DESIGN.md` says, not as white, which is what Paint shows.

### Changed

- `SelectTool::wipe` can hand back the delete as a step, as `drop` does for a move. Ctrl+X calls it without one.
- **Tests.** The `undo` test program has five new cases for the delete and keeps the two that say a cut forgets the steps; `delete` has one for the step a wipe records. One new smoke check, `undo_delete`, presses Delete, Ctrl+Z and Ctrl+Y in the real window, over a box that was not moved and one that was. All forty-seven run with `ctest --test-dir build`.
- `README.md`: a delete is named among the things Ctrl+Z takes back, and what cannot be undone is a cut or a paste.
- `FEATURES.md`: "Every selection action is undoable" in stage 9 is split in three: a move as one undo step and a delete as one undo step, both ticked, and "A cut and a paste are undo steps", unticked. The summary at the top, the undo item of stage 3 and the entries in "Found while building" about what cannot be undone now say a cut and a paste. Two new entries there, for the gaps below.

### Found, not done yet

All three are also in `FEATURES.md`.

- Undo and redo still stop at the last cut or paste of the selection.
- The same box cannot be dragged out twice by hand, because nothing shows which canvas pixel the mouse is on. Zoom and the pixel grid of stage 6 are what would help.
- A click on the toolbox puts down a selection that hangs over the left edge, and crops it. Paint does the same when a tool is chosen, so nothing is planned; Ctrl+Z recovers the pixels.

## 2026-12-07: undo and redo

Later the same day as the selection below. Ctrl+Z takes back the last thing done: a pencil stroke, a line, a rectangle, an ellipse, a resize of the canvas or a move of the selection. Pressed again, it goes back through the ones before, in turn. Ctrl+Y brings back what Ctrl+Z took back. A canvas shrunk by accident no longer loses what was cropped off, and a moved selection can be put back where it was. A delete, a cut and a paste are not undo steps yet.

### Added

- **Ctrl+Z.** Takes back the last step: every pixel it changed gets back the colour it had before, alpha included. Pressed again, it takes back the step before that, and so on, the latest first.
- **Ctrl+Y.** Brings back the step undone last, exactly as it was. Pressed again, it brings back the one undone before that, so the steps return in the order they were made. Undo and redo can go back and forth any number of times.
- **One stroke, one step.** A pencil stroke is everything drawn between the button going down and coming up, however far the mouse went. A click is a stroke of one pixel. A stroke with either button is a step.
- **One shape, one step.** A line, a rectangle or an ellipse, outline or filled, becomes a step when the button comes up and it is drawn. Strokes and shapes are taken back in the order they were drawn, whichever tool is chosen when Ctrl+Z is pressed.
- **One resize, one step.** A resize by the corner handle remembers the old size and the pixels it cropped off. Ctrl+Z gives the canvas its old size back with those pixels in place; Ctrl+Y resizes it again, with new area in the colour it was first given. Strokes and shapes from before a resize can be undone once the resize has been.
- **One move, one step.** A move of the selection runs from the first drag, which lifts its pixels, to the moment they are put down, however many drags come between. Ctrl+Z after that puts the pixels back where they were lifted from and gives the hole and the place they landed on what they had before, anything that hung over the canvas's edge included. Ctrl+Y makes the hole and puts them down again.
- **Ctrl+Z while the selection floats.** Before the moved pixels are put down, Ctrl+Z takes the move back just the same and drops the selection. Ctrl+Y then brings the move back with the pixels put down where they were floating.
- **History.** `src/core/history.h` has the step, which is either the pixels a change set with what each was before, or a change of canvas size, and the lists of steps that can be undone and redone. The pencil records its stroke as it draws and hands it over when the button comes up; the shape tool hands over what it drew, and the select tool what a move changed when it puts the pixels down.
- **Key events.** Y and Z are passed on along with Delete, C, V and X.
- **Tests.** Two new test programs, `history` and `undo`, and five new smoke checks, which press the real keys in the real window: `undo` over two crossing strokes, `redo` over the same two, `undo_shape` over a filled rectangle drawn on a stroke, `undo_resize` over a canvas cropped through a stroke, and `undo_move` over a moved block, floating and put down. The `move` test program has new cases for the step a move records. All forty-six run with `ctest --test-dir build`.
- **Screenshots.** `undo-two-strokes` and `undo-last-stroke-taken-back`: a black and a blue stroke that cross, then the black one alone and whole after one Ctrl+Z. `undo-shape-over-strokes` and `undo-shape-taken-back`: a filled blue ellipse over two strokes, then the strokes whole again. `undo-resize-cropped` and `undo-resize-brought-back`: a canvas cropped to 300 × 200, then at its old size with all that was on it. `undo-move-floating` and `undo-move-put-back`: a moved box floating beside its yellow hole, then back where it was. Ctrl+Y gives back the first picture of each pair, the last with the box put down.

### Decided

- Undo is Ctrl+Z and redo is Ctrl+Y. Z and Y without Ctrl do nothing, so they are free for other uses.
- While a mouse button is held on the canvas or on the resize handle, Ctrl+Z and Ctrl+Y wait, as the other keys do. A stroke cannot be undone half-way through, nor a shape, a resize or a selection while it is dragged.
- A stroke or a shape that changes no pixel, such as white drawn on white, is not a step. Every Ctrl+Z that does anything changes the picture.
- Drawing a new stroke or shape after an undo discards the redo steps, as `DESIGN.md` says, and so does a resize. One that changes no pixel is not a step and discards nothing.
- A drag of the resize handle that ends at the size the canvas has is not a step.
- Undoing or redoing a resize drops the selection, as resizing by the handle does. Undoing or redoing a stroke or a shape keeps a box that is marked.
- A resize puts a moved or pasted selection down before it crops, as before. For a moved one that makes two steps, the move and then the resize.
- A move becomes a step when its pixels are put down, by whatever puts them down: a click outside the box, a new box, another tool, the eyedropper, a resize. Marking a box, and taking hold of one without dragging, are not steps.
- While moved pixels float, Ctrl+Z takes back their move and nothing more, and Ctrl+Y does nothing: the move in progress comes after anything that was undone. Putting the pixels down discards the redo steps, as drawing does.
- Taking back a move while its pixels float drops the selection. The box is not marked again where it was.
- A selection put down exactly where it was lifted from has changed nothing and is not a step. Ctrl+Z while it floats there drops it and goes no further back.
- A redone move is put down. It does not float again.
- The two colours, the tool and the shape style are not part of what is undone or redone. A redone stroke comes back in the colour it was drawn in, whatever the colours are now.
- With nothing to take back, Ctrl+Z does nothing; with nothing undone, Ctrl+Y does nothing.
- Anything else that changes the picture makes the program forget the steps before it, undone ones included: Delete, Ctrl+X and Ctrl+V. None of these is an undo step yet, and taking back or bringing back a step from before one would put old pixels over what it did. Ctrl+Z and Ctrl+Y then do nothing until something new is drawn, moved or resized. As each of these becomes a step of its own, it stops forgetting.
- Delete or Ctrl+X on moved pixels that still float throws them away and leaves the hole, as before. That is a delete, not a move, so it forgets the steps too.
- A pasted block is not a step, floating or put down, moved or not: Ctrl+Z does not take it away.
- What changes no pixel keeps the steps: picking a colour, the eyedropper, choosing a tool or a style, marking a box and Ctrl+C.
- Ctrl+V forgets the steps although the pasted block only floats over the canvas. Pasting will be a step of its own, and Ctrl+Z should not reach past it to what is underneath.
- The hole of a moved selection keeps the colour it was given when the pixels were lifted, through undo and redo, whatever the secondary colour is by then.

### Provisional, easy to change

- A step is stored as the pixels it changed, in runs along a row: where each run starts, how long it is, and one colour for each of its pixels. That colour is what the pixel was before; undoing the step trades it for the one on the canvas, so an undone step holds what it drew, and takes no more room. A lone pixel takes ten bytes and a pixel in a long run about four, so a pencil stroke is small and a filled shape takes about what its part of the canvas does: 1.2 MB for a filled rectangle over the whole 640 × 480 canvas, 256 MB over the whole of the largest one. A move is stored the same way, as the pixels of the hole and of the landing: up to twice the box, 512 MB for the whole of the largest canvas moved aside. A resize is stored as the old size, the new one, the colour new area was filled with and the cropped pixels, four bytes each: shrinking the largest canvas to nothing keeps 256 MB. How steps are stored is still an open question in `DESIGN.md`.
- Nothing limits the number of steps or the memory they take. That question is open too. Filled shapes and shrinks make it matter: a hundred filled shapes that each cover a 640 × 480 canvas keep 120 MB.

### Changed

- The pencil and the shape tool set their pixels through the step they record, which leaves alone the pixels that already have the colour drawn.
- Moving a selection no longer loses what it covers when it is put down, what was in the hole, or what hangs over the edge: the move's undo step keeps them.
- A resize no longer loses the pixels it crops off: they are kept in its undo step.
- `FEATURES.md`: all four items of stage 3 are ticked, and so is "Resize is one undo step" in stage 7; the key events item of stage 2 names Y and Z; "A drawn shape cannot be taken back" and "Shrinking the canvas loses pixels for good" are gone from "Found while building", the entries there about the selection now say that a delete, a cut and a paste are what is not a step yet; "Every selection action is undoable" in stage 9 says a move is and stays unticked; and there are three new entries for the gaps below.

### Found, not done yet

All three are also in `FEATURES.md`.

- Undo and redo stop at the last delete, cut or paste of the selection. Those still cannot be taken back, and neither can anything done before them.
- Nothing limits how many steps are kept.
- Ctrl+Shift+Z, the other usual key for redo, undoes instead. Whether Shift is held is not passed on yet, so it arrives as Ctrl+Z.

## 2026-12-07: selection

Later the same day as the PNG files below. The toolbox has a sixth tool, select. It marks out a box with a dashed outline, and the box can be moved, deleted, copied, cut and pasted. These are the first things in the program done from the keyboard.

### Added

- **Select tool.** Press on the canvas, drag, and let go: the box between the two pixels, both included, is the selection. It can be dragged in any direction from the first corner, and the picture is not touched.
- **Dashed outline.** The selection is marked on its outermost pixels with dashes four pixels long, black and white in turn, so that it shows on any picture: the black ones on white, the white ones on black. It follows the mouse while the button is held, without leaving a trail, and stays after the button comes up.
- **Moving.** A drag that starts inside the box moves it: the box and its pixels follow the mouse and are shown over the rest of the picture. The place they came from is filled with the secondary colour; with the transparent swatch as secondary colour that hole is see-through.
- **Floating.** A moved selection stays loose until it is dropped. It can be moved again and again: there is only ever the one hole, and what it passes over is not disturbed. When it is dropped, its pixels land where they are and replace what is underneath, see-through pixels included. Nothing is blended.
- **Delete.** The Delete key fills the selected box with the secondary colour and drops the selection. With a floating selection it throws the floating pixels away and leaves the canvas as it is.
- **Copy, cut and paste.** Ctrl+C keeps a copy of the selected box's pixels and changes nothing else. Ctrl+X does the same and then deletes, exactly as the Delete key would. Ctrl+V pastes the copy as a floating selection with its top-left pixel on the canvas's top-left pixel, and chooses the select tool. A pasted selection leaves no hole when it is moved. The copy is kept until the next copy or cut, so it can be pasted any number of times.
- **Key events.** `src/ui/event.h` has a key-down event that carries the key and whether Ctrl is held. The SDL file passes on Delete, C, V and X, and no other key.
- **Toolbox.** One more button, below the ellipse, with a dashed box as its icon. The select tool has no style buttons.
- **Tests.** Four new test programs, `select`, `move`, `delete` and `clipboard`, and five new smoke checks, `select`, `move`, `delete`, `paste` and `cut`, which drag on the real window and press the real keys. One `clipboard` case compares Ctrl+X with Ctrl+C and Delete pixel for pixel. All thirty-nine run with `ctest --test-dir build`.
- **Screenshots.** Eight new ones: `select-dragging`, `select-outline` and `select-outline-zoom`, where the outline passes from white onto black; `move-dragging` and `move-put-down`, and `delete-wiped`, with yellow as the secondary colour; `paste-floating` and `paste-put-down`.

### Decided

Marking a box:

- A selection starts only on the canvas, like a stroke or a shape. While it is dragged out it never reaches outside: when the mouse leaves the canvas, the far corner stops at the canvas edge.
- Both the pixel pressed on and the pixel under the mouse are in the box, as with the rectangle tool, so the same drag with either tool marks the same box.
- A press outside the box drops the selection at once and starts a new box. A click without a drag selects nothing, so a click outside the box is the way to drop it while staying with the select tool. It follows that a single pixel cannot be selected; a box one pixel wide or high can.
- Either mouse button selects and moves, and there is no difference between them. As with the other tools, the button that started the drag owns it until it comes up.
- The outline is drawn over the picture, on the selected pixels at the edge of the box, not around them: the box shown is exactly the pixels selected. The dashes are twice as long as the dots of the outline shown while the canvas is resized, so the two can be told apart. They do not crawl.

Moving and dropping:

- A press inside the box, its edge pixels included, takes hold of it. The pixels are lifted when the mouse first moves to another pixel, so a click inside the box changes nothing at all.
- The hole takes the secondary colour as it is when the selection is first moved. Changing the colour afterwards changes neither the hole nor the floating pixels.
- While it floats, a selection's pixels are not on the canvas: the canvas has the hole and whatever is under the box.
- A selection is dropped by a click outside the box, by choosing another tool, the eyedropper included, and by resizing the canvas, which puts floating pixels down first and then crops or grows. Clicking the select button again, or picking a colour, keeps it.
- A floating box may hang over the edge of the canvas. The pixel it is held by stops at the canvas edge, so some of the box is always on the canvas and can be taken hold of again. What hangs over is kept while the selection floats, is not shown, and is lost when it is put down.

Keys:

- Delete on a floating selection does not wipe the place it floats over. Its pixels are what is selected, and the canvas under them was never part of the selection.
- The fill for Delete and Ctrl+X is the secondary colour when the key goes down, not when the box was marked.
- The copy lives inside the program, as `DESIGN.md` says: it is not put on the system clipboard, and nothing copied in another program can be pasted. The copy of a floating selection is of the pixels that float, overhang included, not of the canvas under them.
- Pasting drops the selection there was first: a floating one lands where it is, and the box that was copied from simply loses its outline. Pasting twice without moving puts the first copy down in the corner and floats the second over it.
- Pasting chooses the select tool, whichever tool was in use, since a selection only lasts while that tool is chosen.
- With nothing selected, Delete, Ctrl+C and Ctrl+X do nothing, and the earlier copy is kept. With nothing copied, Ctrl+V does nothing. C, V and X without Ctrl do nothing, so they are free for other uses; Delete works with or without Ctrl. Backspace does not delete.
- While a mouse button is held on the canvas or on the resize handle, the keys wait, as the other mouse buttons do.
- A key held down counts once: the repeats the keyboard sends are not passed on. Holding Ctrl+V would otherwise paste over and over.
- A copy larger than the canvas, which can happen when the canvas is made smaller after copying, is pasted whole and hangs over the right and bottom edges.

### Changed

- The rectangle and ellipse style buttons are one place lower, below the new button.
- The walk around a rectangle's outermost pixels is now one routine in `src/ui/pixels.h`, shared by the resize outline and the selection outline. It takes the area to stay inside, since a floating box can reach past the canvas.
- `FEATURES.md`: in stage 9 the select tool, the move, copy and paste, and "replace what is underneath" are ticked, with a new ticked item for the Delete key; the key events item of stage 2 is split, with key down for Delete, C, V and X ticked. The select tool's outline is now called dashed where it was called dotted. The gaps below have unticked items and entries under "Found while building".

### Found, not done yet

All but the last two are also in `FEATURES.md`.

- Nothing done with a selection can be taken back, because there is no undo yet: what a moved or pasted selection covers when it is put down, what was in the hole, what Delete or Ctrl+X wipes, and any part left hanging over the edge are gone.
- A move cannot be abandoned mid-drag, as a shape cannot.
- A selection cannot be flipped or rotated yet.
- There is no key to drop the selection or to select the whole picture.
- A copy larger than the canvas loses what hangs over when it is put down. Paint makes the canvas larger instead; which it should be is not decided.
- Saving will have to take a floating selection into account, by putting it down first or by writing its pixels over the canvas's. Nothing saves from the window yet, so nothing goes wrong today.
- When the canvas can be scrolled, its top-left corner may be out of sight. The paste should then go to the top-left corner of what is on screen.
- The canvas, a floating selection and the copy kept for pasting each hold their own pixels: for the whole of the largest canvas, 256 MB each.
- Shift and the other keys are still not passed on, so everything else in `FEATURES.md` that needs key events still waits.
- The outline does not crawl, as the "marching ants" of other paint programs do. The window is repainted only when something changes, and nothing in the program runs on a timer.
- All the earlier screenshots show five tool buttons or fewer.

## 2026-12-07: PNG files

Later the same day as the shape tools below. The program can now read and write PNG files, with the compression, the decompression and both checksums written by hand: no image library and no zlib. `minipaint picture.png` starts with that picture on the canvas. Saving is only half there: the writer is built and tested, but no key or button calls it yet, so a picture cannot be saved from the window.

### Added

- **PNG writer.** `src/core/png` turns a canvas into the bytes of a PNG file, `encode_png`, and writes them to a file, `save_png`. Every pixel is written exactly as it is on the canvas, alpha included. Before compression each row is put through all five PNG row filters, and the one that leaves the smallest numbers is kept.
- **Compressor.** `src/core/deflate` makes the zlib stream that holds a PNG's pixels. It looks back up to 32,768 bytes for repeats, and writes each block in whichever of the three deflate block types comes out smallest: Huffman codes made for that block, the fixed codes, or the bytes as they are. It takes its input a piece at a time and its memory use is fixed, so saving the largest canvas needs little more memory than the canvas itself.
- **Checksums.** `src/core/checksum` has CRC-32, which closes every PNG chunk, and Adler-32, which closes the compressed data.
- **PNG reader.** `src/core/png` has `decode_png`, which turns the bytes of a file into a picture, and `load_png`, which reads the file. The canvas takes the file's size and pixels. When a file is refused, the canvas is left exactly as it was and the reason comes back as text.
- **The kinds of file it reads.** All five kinds of PNG at 8 bits or fewer, not interlaced, from whichever program wrote them:
  - red, green and blue at 8 bits, with alpha, which is what we write, and without, which is what most photographs are;
  - palette pictures at 1, 2, 4 or 8 bits a pixel, with the alphas of the palette's colours if the file gives them;
  - greyscale at 1, 2, 4 or 8 bits, and at 8 bits with alpha. A shade becomes a colour whose red, green and blue are alike: the 2-bit shades are 0, 85, 170 and 255.

  All twenty-one pictures in `screenshots/` open, seventeen of them palette files and four greyscale, each with exactly the pixels ImageMagick's `convert` finds in it. 16-bit files and interlaced files are refused with a message that names the kind.
- **Decompressor.** `src/core/inflate` reads a zlib stream from any compressor: all three deflate block types, and the Adler-32 at the end. It takes the stream in the pieces a PNG file holds it in and hands the bytes on a batch at a time, so its memory use is fixed.
- **File checks.** The signature, the CRC of every chunk, the header's values, the order of the chunks, the palette, the compressed data and its checksum, the filter of every row, and the amount of pixel data against the picture's size. A file that fails any of them is refused as damaged or cut off, with which.
- **Transparency on load.** Pixels with no alpha at all become one value, transparent black, whatever colour the file gave them, as `DESIGN.md` asks. Any other alpha keeps its colour exactly.
- **Opening the file named on the command line.** `minipaint picture.png` starts with that picture: the canvas takes its size and pixels, see-through parts show over the checkerboard, and it can be drawn on like any other.
- **A file that cannot be opened stops the program.** It prints the reader's reason, for example "minipaint: cannot open notes.png: not a PNG file", and quits with status 1 before any window opens. It does not start on a blank canvas.
- **Tests.** Six new test programs and three new smoke checks. All thirty tests run with `ctest --test-dir build`.
  - `checksum` compares both checksums with published values and with slow versions written straight from their definitions.
  - `deflate` checks short inputs against bit patterns worked out by hand from the format's specification, bytes that do not compress being stored as they are, how much repetitive input shrinks, and that cutting the input into pieces changes nothing.
  - `inflate` decompresses streams put together bit by bit from the specification, streams made by zlib, and what our own compressor writes for inputs of every length from 0 to 600 bytes and of every sort up to a megabyte. It cuts three short streams off at every length and changes every bit of them in turn: each is refused, or still gives the right bytes. Streams that break the format in eighteen particular ways are refused, and so are 30,000 streams of garbage.
  - `png` checks the written file's structure and the CRC of every chunk, a one-pixel picture byte for byte, which filters simple pictures get, and writing to disk, including a file that cannot be written.
  - `png_read` reads back what the writer writes, and files of each kind put together by hand: rows of every depth worked out by hand, every size from 1 × 1 to 12 × 12 or every width from 1 to 20, the longest sides, two rows worked out with each of the five filters for each size of pixel, palettes of one colour and of 256, alphas, pixel data cut into two chunks at every place, chunks that have to be skipped, and an animated file. It checks that a file of each kind cut off at any length, or with any one bit changed, is refused; that 16-bit and interlaced files are refused by name; and that headers that make no sense, pictures too large, chunks out of place, each thing that can be wrong with a palette and wrong pixel data are each refused for the right reason.
  - `png_convert` saves 100 pictures and has ImageMagick's `convert` read each one back: it must open the file without complaint, report 8-bit RGBA of the right size, and give back exactly the canvas's pixels; our own reader must give them back too. The other way, it reads 85 files written by `convert` and must find in each what `convert` itself finds: 19 with alpha, 14 without, 23 palette files and 29 greyscale, at every depth up to 8 bits, at several of zlib's compression settings, with and without filtered rows, and the kinds `convert` picks when left to choose. Nine more files from `convert`, 16-bit, interlaced or with one colour marked as transparent, must be refused by name.
  - The smoke check `open` starts the program with a 300 × 200 picture that has opaque, see-through and half see-through parts, looks at the window for each of them and for where the canvas ends, and draws a line across the picture. `open_new` starts it with the name of a file that does not exist. `open_refused` starts it, with no screen to open a window on, with a text file, an empty file, a cut-off PNG, a 16-bit PNG and two file names, and expects each exact message and exit status.

### Decided

Writing:

- The one format is red, green, blue and alpha at 8 bits each, not interlaced, with only the three chunks a PNG must have: header, pixels, end. The pixels go into a single chunk, however large the canvas. Nothing is written about gamma or colour profiles, in line with "pixels are shown as stored".
- Fully transparent pixels are written with whatever colour they have on the canvas. `DESIGN.md` gives them all one value when a file is opened, not when it is saved.
- Saving writes the new file straight over the old one. When it fails, `save_png` returns false with the reason as text, for example "cannot write drawing.png: Permission denied".
- The compressor works about as hard as zlib does at its usual setting. Given the same filtered rows of nine sample pictures, its output was never larger than zlib's and up to 8% smaller.

Reading:

- A picture larger than the largest canvas, 8192 × 8192, is refused, not cropped.
- A refused file changes nothing: the picture is built to one side and takes the canvas's place only when the whole file has been read and checked.
- A wrong CRC refuses the file whichever chunk it is in, also one that would have been skipped.
- Chunks the reader has no use for are skipped: gamma, text, dates, the frames of an animation, and a palette that comes with a picture of another kind. A chunk it does not know and that is marked as one a reader must understand refuses the file.
- Three things are let through that a stricter reader would refuse, because the picture is all there: bytes after the end of the file's last chunk, pixel data beyond the last row, and bytes after the end of the compressed data. So is a palette with more colours than the depth can number, as `convert` reads it.
- The pixel chunks must be side by side, as the format says. A file with another chunk between them is refused.
- In a block with its own codes, a distance code that has one code of one bit, or none, is accepted, as zlib accepts it; some compressors write that. Any other code that leaves bit patterns unused is refused.
- A palette file is refused as damaged if it has no palette before its pixels, two palettes, a palette of no colours, of more than 256, or of a length that is not whole colours, or if a pixel has the number of a colour the palette does not have. `convert` reports an error for that last one too.
- A palette's alphas are refused as damaged if they come before the palette or after the pixels, come twice, or are more than the palette has colours. `convert` only warns about these and opens the picture with every colour opaque; here the file is refused, because what should be seen through is not known.
- An RGB or greyscale file without alpha may mark one colour as transparent, in a chunk of its own. Reading that is a separate item in stage 8, so such a file is refused by name for now: opened as it stands it would show that colour where it should show nothing.
- The message for the kinds still refused reads, for example, "the picture is 16-bit RGBA, and so far only pictures of 8 bits or fewer that are not interlaced can be opened".

The program:

- A refused file quits with the message; it does not start blank, because a save would then write over the file that could not be read. This settles two questions that were open: what happens, and where the reason is shown.
- A name with no file behind it yet starts on the blank white canvas, without a message, as stage 5 plans it: with no file dialogs, that is how a new picture will get its name. Nothing is written to that name yet.
- More than one file name is an error: "usage: minipaint [file.png]", status 2.
- The file is read before SDL is started, so a refused file needs no screen and no window flashes up.

### Changed

- `DESIGN.md`: the saved format spelled out; what happens to a file that cannot be opened and to a picture larger than the largest canvas; `checksum` added to the code layout.
- `FEATURES.md`: in stage 5 the checksums, the compressor, the PNG writer and the `convert` check are ticked. In stage 8 everything is ticked except 16-bit files, interlaced files, single-colour transparency and the `convert` check in every format, each with a note of how far it is. Three new unticked items in stage 5 and one new ticked item in stage 8 come from the gaps below, which are listed under "Found while building" with the decisions still needed.
- `README.md`: how to start the program with a picture, and that it cannot be saved yet.

### Measured

- A new 640 × 480 canvas saves as 2,241 bytes, and one with a few shapes on it as about 13,000.
- Saving a 640 × 480 picture takes 60 to 90 ms and reading one about 20 ms. The largest canvas, 8192 × 8192, takes about 20 seconds to save and 5 to read. These are with the build as `CMakeLists.txt` sets it up, which asks the compiler for no optimisation; with `-O2` they come to 15 to 25 ms, 7 ms, 5 seconds and 1.5 seconds.
- While a file is being read there are two canvases in memory, the old and the new. For the largest canvas that is twice 256 MB.

### Found, not done yet

All but the last three are also in `FEATURES.md`, under "Found while building" or as notes on unticked items.

- The picture cannot be saved from the window. Ctrl+S is the next item of stage 5 and needs the key events of stage 2; the file name from the command line is used only for opening so far.
- A save that fails part-way, on a full disk for example, leaves a cut-off file where the old one was. Writing the new file beside the old one and swapping them at the end would avoid that.
- With no dialogs there is nowhere yet to show the reason a save failed.
- 16-bit files and interlaced files of every kind are refused, and so is an RGB or greyscale file that marks one colour as transparent.
- An opened picture larger than 756 × 552 does not fit in the window, which stays 800 × 600. Making the window bigger shows more of it; scrolling is stage 6.
- The build is not optimised, which makes saving and opening about four times slower than they could be. Nothing else in the program is slow enough for this to have mattered before.
- The row filters are chosen by the rule the PNG specification suggests, which suits flat drawings and photographs. A picture with few colours and a lot of fine detail can come out up to 60% larger than it would with no filtering at all: ImageMagick's 640 × 480 logo saves as 67 KB, against 42 KB unfiltered. `convert` writes 73 KB for the same picture in the same format.
- A mistyped file name starts a blank canvas without a word, since a name with no file behind it is a new picture.
- The window's title does not show which file is open.
- `png_convert`, the only check against another program, is skipped on a machine without ImageMagick. The other test programs do not need it.

## 2026-12-07: shape tools

Later the same day as the first build below. The toolbox went from two tools to five: a straight line, a rectangle and an ellipse joined the pencil and the eyedropper. Each shows what it will draw while it is being dragged, and the rectangle and the ellipse can be an outline or filled. Nothing can be undone, saved or opened yet.

### Added

- **Line tool.** Press on the canvas, drag, and let go: a one-pixel straight line is drawn from where the button went down to where it came up.
- **Rectangle tool.** The same drag marks out a box, in any direction from the first corner, and the box's outline is drawn, one pixel wide, on its outermost pixels.
- **Ellipse tool.** The drag marks out a box in the same way and the ellipse that just fits it is drawn as a one-pixel outline. It touches the middle of all four sides of the box, has no gaps, and is the same in each of its four quarters. A square box gives a circle. The box itself is never shown.
- **Preview while dragging.** While the button is held the window shows the shape up to where the mouse is now, and it follows the mouse without leaving a trail. The preview is exactly what letting go will draw: the same pixels in the same colour, so a transparent shape shows the checkerboard. The canvas itself is not changed until the button comes up.
- **Filled rectangles and ellipses.** With the filled style chosen, the rectangle and ellipse tools draw the whole shape, edge and inside, in one colour. A filled ellipse has exactly the edge of the outline for the same box. With the outline style, what is inside the shape is left as it was.
- **Style buttons.** While the rectangle or the ellipse tool is selected, the toolbox shows two more buttons below the tool buttons, under a dividing line: outline and filled. A left click picks one, and the one in use has a white face, like the current tool. They are away while any other tool is selected, the borrowed eyedropper included.
- **Toolbox.** Three more buttons, below the eyedropper: line, rectangle and ellipse, each with its own icon.
- **Two colours.** With all three tools the left button draws in the primary colour and the right in the secondary, as with the pencil.
- **Tests.** Three new test programs, `line`, `rectangle` and `ellipse`, and more cases in `draw` and `toolbox`. Five new smoke checks, `line`, `rectangle`, `filled`, `ellipse` and `filled_ellipse`, each hold a drag on the real window, move it and let go; the `startup` check now also looks for the absence of style buttons. The `draw` tests check every box size from 1 × 1 to 64 × 64 for an ellipse outline that fits its box, is in one piece, matches left to right and top to bottom and cannot be leaked through, and for a filled ellipse that is that outline plus what it shuts in. All twenty-one run with `ctest --test-dir build`.
- **Screenshots.** Ten new ones, a pair for each step: the shape while the button is still held (`…-preview-dragging`) and the window after letting go (`…-drawn`), for `line`, `rectangle`, `filled` (rectangles), `ellipse` and `filled-ellipse`.

### Decided

- A shape starts only on the canvas, like a pencil stroke. It may reach outside, and is then cut off at the canvas edge.
- A shape belongs to the button that started it. Until that button comes up the other buttons do nothing, as with the pencil.
- A click without a drag leaves a single pixel. A rectangle one pixel high or wide is a straight line, and an ellipse in a box one or two pixels wide or high has no room for an inside, so all of the box is drawn.
- There are two styles, outline and filled, as `DESIGN.md` says. A filled shape is one colour throughout. Paint's third style, an outline in one colour filled with the other, is left out.
- The rectangle and the ellipse share one style setting. It starts as outline, and is kept when another tool is used in between.
- The style buttons are the same size as the tool buttons and stacked the same way. Like them, a style button that does not fit above the palette strip is left out, and the dividing line goes when neither fits.
- After one pick the eyedropper hands back to whichever tool was in use before it, the shape tools included.

### Changed

- The pencil's line code is now one routine that walks the pixels of a line, shared with the line tool and its preview.
- `FEATURES.md`: line, rectangle and ellipse are ticked, with "outline or filled" split into separate items, and two new unticked items in stage 4 for the gaps below.

### Found, not done yet

The first three are also in `FEATURES.md` under "Found while building", and the first two have new unticked items in stage 4.

- A shape cannot be abandoned mid-drag. Letting go always draws it. Paint abandons the shape when the other mouse button is pressed during the drag; here that press is ignored.
- There is no Shift to hold a line to level, upright or 45°, or a rectangle or ellipse to a square or circle. There are no key events yet.
- A drawn shape cannot be taken back, because there is no undo yet. A filled rectangle or ellipse can cover a large part of the picture this way.
- The style buttons picture rectangles even while the ellipse tool is selected, and the rectangle tool's own button shows an outline whichever style is in use.
- The style buttons sit right below the last tool button, so they will move down as tools are added.
- Most of the new screenshots were taken as each tool was built and show the toolbox as it was then: three tool buttons in the `line` pair, four in the `rectangle` and `filled` pairs, and no style buttons in the `ellipse` pair. The `filled` pair shows the style buttons one place higher than they are now. Only the `filled-ellipse` pair shows the toolbox as it is. The eyedropper and resize screenshots from the first build show two tool buttons.

## 2026-12-07: first build

Later the same day as the design below. minipaint went from printing its name to a window you can draw in: a blank white 640 × 480 canvas, a pencil with two colours, a palette, an eyedropper, and a canvas that can be resized by dragging its corner. Nothing can be undone, saved or opened yet.

### Added

- **Structure.** `src/core` (the picture), `src/ui` (the window's contents) and `src/sdl` (the only code that includes SDL). `core` and `ui` are built as libraries that are not given SDL.
- **Canvas.** Colour with red, green, blue and alpha. A pixel grid with get and set that are safe outside its edges, starting opaque white and limited to 8192 × 8192.
- **Window.** The app takes our own events (mouse down, move and up, window resized) and paints the whole window into its own pixel buffer, with the canvas blended over a checkerboard by its alpha. The SDL file opens a resizable window, passes events on and shows the buffer, repainting only when something changed.
- **Pencil.** Each mouse position is joined to the one before with a gap-free line, so a fast-moving mouse leaves a connected stroke. A stroke starts only on the canvas, is cut off at the canvas edge, and belongs to the button that started it.
- **Two colours.** The left button draws with the primary colour and the right with the secondary.
- **Palette.** A strip along the bottom of the window with one row of 17 swatches, the last one transparent. A left click on a swatch sets the primary colour, a right click the secondary. Two overlapping boxes at the left end show both, the primary in front.
- **Toolbox.** A column of icon-only buttons down the left edge, with a pencil and an eyedropper. The current tool's button has a white face.
- **Eyedropper.** A click on the canvas takes that pixel's colour, alpha included, as the primary colour, or as the secondary with the right button.
- **Canvas resizing.** A small handle just outside the canvas's bottom-right corner. Dragging it shows a dotted outline of the size to come, and the canvas is resized on release. New area is filled with the secondary colour and shrinking crops. The size stops at 1 × 1 and at 8192 × 8192.
- **Tests.** A home-made check macro and six test programs that need no screen: `canvas`, `draw`, `app`, `toolbox`, `resize` and `palette`. Seven smoke checks in `tests/smoke.sh` run the real program under `xvfb-run` and drive it with `xdotool`: `startup`, `pencil`, `palette`, `secondary`, `eyedropper`, `edge` and `resize`. All thirteen run with `ctest --test-dir build`.
- **Screenshots.** `screenshots/` has the window after each step, taken under `xvfb-run`. Five of them predate the toolbox and show the earlier layout: `blank-canvas`, `pencil-diagonal-drag` and its zoom, `palette-red-drag` and `secondary-blue-drag`.

### Decided

- A new canvas is 640 × 480.
- The palette colours stay for now: black, white, dark grey, light grey, dark red, red, olive, yellow, dark green, green, teal, cyan, navy, blue, purple, magenta, transparent.
- The primary colour starts as black and the secondary as white.
- After one pick the eyedropper hands back to the tool used before it.
- New canvas area is filled with the secondary colour, as `DESIGN.md` already said.

### Provisional, easy to change

- The window opens at 800 × 600.
- The toolbox is 36 pixels wide and the palette strip 40 pixels high, both light grey. The canvas's top-left pixel is at 44,8 on a mid-grey background.
- The checkerboard uses 8-pixel white and light-grey squares.
- The two tool icons are 16 × 16 pixels, drawn by hand in `src/ui/toolbox.cpp`. The resize handle is 8 pixels square.

### Found, not done yet

These are also listed in `FEATURES.md` under "Found while building".

- The canvas can only be resized from its corner. The right-edge and bottom-edge grips are missing.
- There is no scrolling. When the canvas is bigger than the window, the part that does not fit and the corner handle are out of reach until the window is made bigger.
- There is no undo, so pixels cropped off by shrinking the canvas are lost.
- The toolbox is the only way to switch tools. Keyboard shortcuts are still undecided, and there are no key or wheel events yet.

### Removed

- `src/main.cpp`, which only printed the program's name. The program now starts in `src/sdl/main.cpp`.

## 2026-12-07: design

Design day. No program code changed; minipaint still only prints its name.

### Added

- `DESIGN.md`: what minipaint keeps and leaves out compared to MS Paint, and why. Covers the tool set, canvas resizing by dragging (up to 8192 × 8192), a canvas with transparency where tools replace pixels and never blend, opening any PNG and saving one format, the `core` / `ui` / `sdl` code layout, painting the whole window into our own buffer, and testing without a screen.
- `FEATURES.md`: checklist of everything planned, in nine stages in build order, plus the decisions still needed before certain stages can start. No boxes are ticked.
- `CHANGELOG.md`: this file.

### Decided to leave out

- Text tool (for now), menu bar and file dialogs, image formats other than PNG, system clipboard for images, free-form select, stretch/skew, curve, polygon, rounded rectangle, airbrush, printing.
- In PNG files: animation frames, colour profiles and gamma, and 16-bit depth (reduced to 8 on load).

### Still open

- Default size of a new canvas, how undo stores its steps, the palette colours and keyboard shortcuts, and what happens when closing with unsaved changes.
