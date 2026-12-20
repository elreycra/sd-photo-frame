"""All sizes for the enclosure, in millimetres. Change a value here, then run the
scripts again. Nothing else holds a size of its own.

Every value says where it comes from:
  SOURCE   read from a drawing, a 3D model or a shop page
  DERIVED  worked out from SOURCE values
  CHOICE   our own design choice
  GUESS    not confirmed. Measure the real part, then change it

Axes, seen from the BACK of the frame in landscape: x to the right, y up, z towards you.
Zero is the middle of the screen, on the front of its glass. Fusion uses the same axes.
The screen goes in turned by 180 degrees compared with Waveshare's drawing of its back, so
its two sockets are on the right. That puts the power socket close to the main board.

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
SCREEN_RIBBON = (71.03, 19.3)       # DERIVED ribbon socket. The cable leaves it towards -x
SCREEN_POWER = (71.03, -24.7)       # DERIVED two-wire 5 V socket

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
CARD_WINDOW = (49.0, 98.0, -98.5, -76.5)   # CHOICE opening in the cover: x1, x2, y1, y2

# Holder ring. Printed with its front face on the bed.
RING_FLOOR = 1.6        # CHOICE thickness of the front of the hollow strips
RING_WALL = 1.5         # CHOICE outer wall of the strips above and below the screen
RING_INNER_WALL = 2.0   # CHOICE wall between a strip and the screen
RING_INNER_TOP = 6.0    # CHOICE that wall stops here, so cables and air pass over it
CABLE_GAP = (5.0, 40.0) # CHOICE x1, x2 of the gap in it for the ribbon and power cables
CORNER_R = 2.0          # CHOICE
BOSS_D = 7.0            # CHOICE posts that the cover screws go into
PILOT_D = 2.7           # CHOICE an M3 screw cuts its own thread in this
PILOT_DEPTH = 10.0      # CHOICE
M3_HOLE = 3.4           # CHOICE
M25_HOLE = 2.9          # CHOICE
SCREW_Y = 87.5          # CHOICE M3 screws, above and below the screen
SCREWS_TOP = (-115.0, -60.0, -35.0, 40.0, 115.0)   # CHOICE x of each
SCREWS_BOTTOM = (-115.0, -60.0, -35.0, 112.0)      # CHOICE x of each
BOARD_PLAY = 0.25       # CHOICE play around the main board
BOARD_LEDGE = 1.0       # CHOICE ledges under the edge. Real parts start 1.4 from the edge
RIB_PLAY = 0.15         # CHOICE between the board and the ribs that hold it down

# Back cover. Printed with its outside face on the bed.
JOINT_PLAY = 0.1        # CHOICE taken off each side of a joint
SLOT_W = 3.0            # CHOICE slots that let heat out
SLOT_L = 36.0           # CHOICE
SLOT_STEP = 8.0         # CHOICE
NUT_AF = 5.6            # CHOICE M3 nuts are 5.5 across the flats
NUT_T = 2.6             # CHOICE M3 nuts are 2.4 thick

# Stand. One mounting point works for landscape and portrait, because it is equally far
# from the bottom edge both ways. In portrait the +x side, with the USB-C plug, is down.
MOUNT_X = 12.7          # CHOICE
MOUNT_Y = 12.7          # CHOICE
MOUNT_PITCH = 40.0      # CHOICE four M3 screws in a square
STAND_W = 50.0          # CHOICE
STAND_PLATE_T = 4.0     # CHOICE
STAND_FOOT = 8.0        # CHOICE length of the foot on the table
STAND_REACH = 75.0      # CHOICE how far the foot stands behind the cover
STAND_LEAN = 12.0       # CHOICE degrees the frame leans back

# Clips that hold everything in the store frame. They depend on RABBET_DEPTH.
CLIP_W = 14.0           # CHOICE
CLIP_T = 3.0            # CHOICE
CLIP_TAB = 8.0          # CHOICE reach over the cover
CLIP_FOOT = 13.0        # CHOICE reach over the back of the frame
CLIP_HOLE = 3.4         # CHOICE for a small wood screw, about 3 x 10
