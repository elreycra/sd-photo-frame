"""ON HOLD, the parts are being chosen again. All sizes of the all-in-one unit, in millimetres. This is the only place that holds them.

The unit is the Guition JC8012P4A1. Nobody in this project has held one yet. Every value says
where it comes from:
  SOURCE   printed as a number in the maker's drawing, or on the page named next to it
  SCALED   measured off the lines of that drawing, good to about 0.5 mm
  PHOTO    measured off the maker's photo of the board, good to about 2 mm
  GUESS    not confirmed. Measure the real unit, then change it
  CHOICE   our own

The drawing is 3-Structure_Diagram/4.pdf in
https://github.com/Massmore/GuitionP4_10.1_JC8012P4A1C_SKU-0249-6 , the photo is 2.jpg there.
That folder has no licence, so none of its files are copied here. Only numbers were read.

Axes, seen from the BACK of the frame in landscape: x to the right, y up, z towards you. Zero
is the middle of the PICTURE, on the front of the glass, so that the border is even. The unit
sits the same way up as in the rear view of the drawing: USB-C on the left, card slot at the
bottom. That is upside down compared with the maker's product photos, so the firmware has to
turn the picture. In portrait the USB-C side (-x) is down.
"""

# --- Outside -----------------------------------------------------------------------
UNIT_W, UNIT_H = 242.8, 158.7       # SOURCE each +-0.3
UNIT_R = 10.0                       # SCALED round corners
GLASS_W, GLASS_H = 239.3, 155.2     # SOURCE
PICTURE_W, PICTURE_H = 216.58, 135.36       # SOURCE
PLATE_T = 7.0                       # SOURCE front of the glass to the flat back
UNIT_T = 22.51                      # SOURCE front of the glass to the back of the box
BOX_W, BOX_H = 138.35, 93.5         # SOURCE the raised box in the middle, 15.51 deep
WEIGHT_G = 550.0                    # SOURCE "approx. 550 g", https://www.laskakit.cz/en/guition-jc8012p4a1c-esp32-p4-c6-m5-vyvojovy-modul-s-displejem-10-1--800x1280/

# The picture is not in the middle of the unit. SCALED: 1.4 sideways and 1.2 up or down.
# GUESS: which way, because the drawing does not say how its front and rear view are turned.
UNIT_AT = (-1.4, -1.2)              # middle of the unit, seen from the middle of the picture
BOX_AT = (UNIT_AT[0] + 0.7, UNIT_AT[1])     # SCALED

# --- Six posts with brass threads ------------------------------------------------------
# SOURCE 15 from every edge, the middle ones 122.8 from one end and 90 from the other.
POSTS = [(UNIT_AT[0] + x, UNIT_AT[1] + y) for y in (64.35, -64.35) for x in (-106.4, 16.4, 106.4)]
POST_D = 7.5                        # SOURCE
POST_T = PLATE_T + 4.5              # SOURCE front of the glass to the tip of a post
SCREW_D = 2.5                       # SOURCE a published wall mount uses M2.5 x 8, https://makerworld.com/en/models/2027800-guition-10-1-esp32p4-jc8012p4a1c-wall-mount
THREAD = 4.5                        # GUESS  usable depth. At least the height of a post

# --- The board inside the box -------------------------------------------------------------
BOARD_W, BOARD_H = 130.8, 81.2      # PHOTO
BOARD_Z = 10.5                      # GUESS  the side with the parts, which faces the back
BOARD_T = 1.6                       # GUESS
PARTS_TOP = 18.5                    # GUESS  tallest part, two round capacitors
CARD_X = BOX_AT[0] - 5.6            # PHOTO  middle of the card
CARD_Y = BOX_AT[1] - BOARD_H / 2    # PHOTO  the slot opens here, downwards in landscape
CARD_Z = BOARD_Z + 1.2              # GUESS  middle of the card
CARD_W, CARD_L, CARD_T = 11.0, 15.0, 1.0    # SOURCE microSD size
CARD_OUT = 2.0                      # GUESS  how far an inserted card sticks out of the slot
SOCKET_W, SOCKET_L, SOCKET_T = 15.0, 15.0, 2.2      # PHOTO, the thickness is a GUESS
USB_X = BOX_AT[0] - BOARD_W / 2 - 0.5       # PHOTO  the sockets end here
USB_Y = [BOX_AT[1] + v for v in (-2.3, 9.0, 21.0)]      # PHOTO
USB_Z = BOARD_Z + 1.6               # GUESS  middle of the sockets
USB_USED = 0                        # GUESS  which of the three we plug the power into
BUTTON = (BOX_AT[0] - 60.0, BOX_AT[1] - 39.0)       # PHOTO  power button
CHIP = (BOX_AT[0] + 15.5, BOX_AT[1] - 11.3)         # PHOTO  main chip, the warmest part
POWER_W = 3.5                       # SOURCE "approximately 700 mA" at 5 V, https://www.guition.com/esp32p4-display-module/10-1-inch-esp32p4-display-module

# --- Power cable ----------------------------------------------------------------------
PLUG_L = 24.0                       # GUESS  stiff part of a straight USB-C plug outside the socket
PLUG_W, PLUG_T = 12.0, 7.0          # GUESS
CABLE_D = 4.0                       # GUESS
CABLE_R = 20.0                      # CHOICE never bent tighter than this, five times its thickness

# --- Shared by every look ---------------------------------------------------------------
OVERLAP = 1.0                       # CHOICE the window hides this much of the picture on each side
WINDOW_W, WINDOW_H = PICTURE_W - 2 * OVERLAP, PICTURE_H - 2 * OVERLAP
PLAY = 0.5                          # CHOICE around the unit

# Parts on the board that stand up. PHOTO, the heights are a GUESS. x, y, width, height, top
PARTS = [(BOX_AT[0] + x, BOX_AT[1] + y, w, h, top) for x, y, w, h, top in (
    (-46.5, -13.6, 7, 7, PARTS_TOP), (-34.2, -5.4, 7, 7, PARTS_TOP), (-10.4, 29.7, 20, 17, BOARD_Z + 5.0),
    (15.5, -11.3, 10, 10, BOARD_Z + 1.0), (47.0, 5.4, 12, 13, BOARD_Z + 2.5))]
