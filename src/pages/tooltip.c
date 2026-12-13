/* Tooltips, as mitsuami's examples/tooltip.rs. Rest the pointer on
   anything here: each shows its tooltip as the platform shows them.
   - A status line cut off at one line, whose tooltip has the whole text.
   - Tooltips on controls, an image and a whole box.
   - A tooltip that changes, and one that goes away. */

#include "pages.h"

static const char status_text[] =
    "Couldn't start the player: /Applications/2ksbox.app/Contents/MacOS/"
    "player exited with status 1 before its window opened.";

typedef struct {
  MimiBool32 running;
  MimiNode button, hover_me;
} State;

static void status(MimiNode page) {
  MimiNode section = ui_section(page, "A long status");
  /* Cut off at one line; the whole of it is in the tooltip. */
  MimiNode line = mimiText(section, status_text, .width = UI_PT(320));
  mimiSetMaxLines(line, 1);
  mimiSetTooltip(line, status_text);
}

static void controls(MimiNode page) {
  MimiNode section = ui_section(page, "On controls");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  MimiNode play = mimiButton(row, "Play");
  mimiSetTooltip(play, "Starts the machine");
  MimiNode sound = mimiCheckbox(row, "Sound");
  mimiSetTooltip(sound, "Emulates a Sound Blaster 16");
  MimiNode memory = mimiNumberInput(row);
  mimiSetLabel(memory, "Memory");
  mimiSetNumberRange(memory, 16, 512, 16);
  mimiSetValueNumber(memory, 64);
  mimiSetTooltip(memory, "Memory in MB");
  /* 2 × 2 blue pixels at a tenth of a pixel to a point: 20 points. */
  uint8_t blue[16];
  for (int i = 0; i < 16; i += 4) {
    blue[i] = 40;
    blue[i + 1] = 90;
    blue[i + 2] = 200;
    blue[i + 3] = 255;
  }
  MimiNode image = mimiImage(row);
  mimiSetLabel(image, "A blue square");
  MimiImagePixels pixels = {.type = MIMI_TYPE_IMAGE_PIXELS,
                            .width = 2,
                            .height = 2,
                            .scale = 0.1f,
                            .data = blue};
  mimiSetImagePixels(image, &pixels);
  mimiSetTooltip(image, "An image");

  MimiNode box =
      mimiColumn(section, .gap = UI_SP(XS), .padding = mimiEdgesAll(UI_SP(MD)));
  mimiSetTooltip(box,
                 "The whole box has a tooltip, where its children have "
                 "none");
  mimiText(box, "A box");
  mimiText(box, "with two lines");
}

static void play_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->running = !s->running;
  mimiSetLabel(s->button, s->running ? "Stop" : "Play");
  mimiSetTooltip(s->button,
                 s->running ? "Stops the machine" : "Starts the machine");
}

static void shown_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetTooltip(s->hover_me, toggled->checked ? "Here I am" : "");
}

static void changing(State* s, MimiNode page) {
  MimiNode section = ui_section(page, "Changing");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  s->button = mimiButton(row, "Play", ui_on(play_clicked, s));
  mimiSetTooltip(s->button, "Starts the machine");
  MimiNode shown = mimiSwitch(row, "Tooltip", ui_on(shown_toggled, s));
  mimiSetChecked(shown, MIMI_TRUE);
  s->hover_me = mimiText(row, "Hover me");
  mimiSetTooltip(s->hover_me, "Here I am");
}

void page_tooltip(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  status(page);
  controls(page);
  changing(s, page);
}
