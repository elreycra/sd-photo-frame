"""All sizes for the enclosure, in millimetres. Change a value here, then run the
scripts again. Nothing else holds a size of its own.

Every value says where it comes from:
  SOURCE   read from a drawing, a 3D model or a shop page
  DERIVED  worked out from SOURCE values
  CHOICE   our own design choice
  GUESS    not confirmed. Measure the real part, then change it

Axes, seen from the FRONT of the frame in landscape: x to the right, y up, z towards
the back. Zero is the middle of the screen, on the front of its glass. Waveshare's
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

# --- Screen: Waveshare 10.1-DSI-TOUCH-A -------------------------------------------
# Drawing on the product page. Screw points checked against Waveshare's 3D model.
SCREEN_W = 239.00       # SOURCE outside, at the glass
SCREEN_H = 147.00       # SOURCE
SCREEN_GLASS_T = 1.10   # SOURCE
SCREEN_BODY_T = 6.60    # SOURCE front of the glass to the metal back
SCREEN_T = 10.80        # SOURCE front of the glass to the tips of the screw posts
PICTURE_W = 216.58      # SOURCE lit area: 1280 x 0.1692 mm per pixel
PICTURE_H = 135.36      # SOURCE lit area: 800 x 0.1692 mm per pixel
# The drawing shows 217.18 x 135.96, centred. That is 0.3 larger on each side, so it looks
# like the clear part of the glass and not the lit area. We use the smaller one.
SCREEN_METAL_X = (-112.58, 118.13)  # DERIVED the metal back is not centred on the glass
SCREEN_METAL_H = 145.10             # SOURCE
SCREEN_SCREW = 2.5                  # SOURCE M2.5 threads in the posts
SCREEN_CORNER_POSTS = [(x, y) for x in (111.83, -106.27) for y in (66.5, -66.5)]   # SOURCE
SCREEN_MIDDLE_POSTS = [(x, y) for x in (41.78, -16.22) for y in (24.5, -24.5)]     # SOURCE
SCREEN_RIBBON = (71.03, -19.3)      # DERIVED ribbon socket. The cable leaves it towards -x
SCREEN_POWER = (71.03, 24.7)        # DERIVED two-wire 5 V socket

# --- Main board: Waveshare ESP32-P4-WIFI6, WITHOUT pin headers ----------------------
# All from Waveshare's 3D model and drawing. Own axes: Y runs along the board from the
# antenna end (0) to the USB-C end, X across it, Z up from the component side.
BOARD_L = 71.06         # SOURCE
BOARD_W = 21.00         # SOURCE
BOARD_PCB_T = 1.60      # SOURCE
BOARD_USB_END = 72.40   # SOURCE the USB-C socket sticks out 1.3 past the board
BOARD_USB_Z = 1.60      # DERIVED middle of the USB-C socket above the component side
BOARD_TOP_T = 4.70      # SOURCE tallest part on the component side
BOARD_BOTTOM_T = 3.30   # SOURCE tallest part on the underside, the speaker socket
BOARD_PINS_T = 11.00    # SOURCE extra depth on the underside if pin headers are soldered on
BOARD_RIBBON_Y = 48.78  # SOURCE display socket. The cable leaves it straight up
BOARD_RIBBON_Z = 4.10   # SOURCE height of that socket
BOARD_POWER_Y = 21.20   # SOURCE 4-pin USB socket, which also gives 5 V
BOARD_BUTTONS_Y = 56.87 # SOURCE BOOT and RESET, on the component side
CARD_MOUTH_Y = 60.96    # SOURCE the card slides out of here towards the USB-C end
CARD_SLOT_X = (4.80, 16.20)   # SOURCE on the underside
CARD_SLOT_T = 2.65      # SOURCE how far the slot stands off the underside
CARD_L = 15.0           # SOURCE microSD size
CARD_INSERTED = 5.2     # GUESS  how much of the card is inside the slot

# --- Cables that Waveshare lists for the kit with this screen -----------------------
RIBBON_L = 200.0        # SOURCE "FFC 22PIN cable ~200mm"
RIBBON_W = 12.0         # GUESS  22 wires at 0.5 plus the edges
RIBBON_BEND = 3.0       # GUESS  height it needs to turn flat above the socket
POWER_L = 150.0         # SOURCE "MX1.25 2PIN to MX1.25 4PIN cable ~150mm"
USB_PLUG_L = 30.0       # GUESS  straight USB-C plug including the first bend of the cable

# --- Mat ----------------------------------------------------------------------
MAT_OVERLAP = 1.0       # CHOICE the window hides this much of the picture on each side
MAT_T = 1.5             # CHOICE common mat board is about 1.4 thick
WINDOW_W = PICTURE_W - 2 * MAT_OVERLAP
WINDOW_H = PICTURE_H - 2 * MAT_OVERLAP

# --- Our holder, a first plan ---------------------------------------------------
PRINT_BED = 220.0       # SOURCE enclosure/README.md
RING_W = FRAME_W - 1.5  # CHOICE 0.75 of play on each side inside the frame
RING_H = FRAME_H - 1.5  # CHOICE
RING_SPLIT_X = -25.0    # CHOICE where the two halves of the holder meet
SCREEN_GAP = 0.5        # CHOICE play around the glass
COVER_SPLIT_X = -45.0   # CHOICE not in line with the holder's joint, so each stiffens the other
COVER_T = 2.5           # CHOICE
COVER_IN_Z = 15.5       # CHOICE inside face of the back cover
# The board lies in the strip below the screen, underside towards the back, USB-C to +x.
BOARD_X = -10.0         # CHOICE x of the antenna end
BOARD_Y = -99.0         # CHOICE y of its lower long edge
BOARD_Z = 10.0          # CHOICE z of the component side, which faces the front
CARD_WINDOW = (49.0, 98.0, -99.5, -76.5)   # CHOICE opening in the cover: x1, x2, y1, y2
