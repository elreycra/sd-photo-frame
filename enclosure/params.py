"""All sizes for the enclosure, in millimetres. Change a value here, then run the
scripts again. Nothing else holds a size of its own.

Every value says where it comes from:
  SOURCE   read from a drawing or a shop page
  DERIVED  worked out from SOURCE values
  CHOICE   our own design choice
  GUESS    not confirmed. Measure the real part, then change it

Axes, seen from the FRONT of the frame in landscape: x to the right, y up, z towards
the back. Zero is the middle of the screen, on the front of its glass. The Waveshare
drawing of the back is a mirror image of this: left there is +x here.

Links for the sources are in NOTES.md.
"""

# --- Store-bought 8x10 frame ---------------------------------------------------
FRAME_W = 254.0         # SOURCE docs/interfaces.md section 6
FRAME_H = 203.0         # SOURCE docs/interfaces.md section 6
FRAME_LIP = 6.35        # SOURCE shop page: overlaps the artwork by about 1/4 inch per side
RABBET_DEPTH = 12.7     # GUESS  six shop listings run from 8.7 to 38.1. Measure your frame
FRAME_BORDER = 15.0     # GUESS  from the opening to the outside edge of the frame
FRAME_GLASS = 0.0       # CHOICE take the frame's glass out. Use about 2 if you keep it

# --- Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1 --------------------------------------
# From the dimension drawing on Waveshare's product page and docs page.
BOARD_W = 250.20        # SOURCE outside, at the front glass
BOARD_H = 169.00        # SOURCE
BOARD_T = 12.00         # SOURCE total thickness
BOARD_R = 7.00          # SOURCE corner radius
FLANGE_T = 3.20         # SOURCE thickness of the wider front part
BODY_W = 245.20         # SOURCE the narrower metal body behind it
BODY_H = 164.00         # SOURCE
BODY_R = 4.50           # SOURCE
PICTURE_W = 217.18      # SOURCE picture area, centred on the board
PICTURE_H = 135.96      # SOURCE

REAR_HOLES = (195.20, 155.00)   # SOURCE spacing of four small holes in the back, centred
REAR_SCREW = 2.5                # SOURCE docs page: rear screws are M2.5
REAR_SCREW_MAX_DEPTH = 4.0      # SOURCE docs page: 4 deep. A longer screw may do damage
# GUESS: that these four are the threaded ones. The drawing does not label them.

# Side with the USB-C ports, power switch and buttons: the +x short side.
PORT_RECESS = 8.00      # SOURCE the ports sit this far in from the edge of the glass
PORT_RECESS_LEN = 80.0  # DERIVED scaled off the drawing, about 1 either way
PORT_Z = 8.7            # GUESS  middle of the USB-C ports, scaled off a distorted side view
# Height (y) of each part. SOURCE for the spacing: connector adapter drawing.
# DERIVED for the position: from the microphone holes in the back view, about 1 either way.
PORTS_Y = {"power switch": 26.0, "boot button": 14.0, "reset button": 2.0,
           "usb-c uart": -12.0, "usb-c otg": -26.0}

# microSD slot on the main circuit board, INSIDE the closed metal case.
CARD_X = -26.35         # DERIVED main board drawing plus its screws in the back view
CARD_MOUTH_Y = -48.5    # DERIVED the card slides out downwards, towards -y

# --- Mat ----------------------------------------------------------------------
MAT_OVERLAP = 1.0       # CHOICE the window hides this much of the picture on each side
MAT_T = 1.5             # CHOICE common mat board is about 1.4 thick
WINDOW_W = PICTURE_W - 2 * MAT_OVERLAP
WINDOW_H = PICTURE_H - 2 * MAT_OVERLAP
