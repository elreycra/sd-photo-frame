"""All sizes of the frame, in millimetres. Change a value here, then run the scripts again.
Nothing else holds a size of its own. Fusion shows the same names under Change Parameters.

Every value says where it comes from:
  SOURCE   read from a drawing, a 3D model or a shop page. Links are in NOTES.md
  DERIVED  worked out from SOURCE values
  CHOICE   our own design choice
  GUESS    not confirmed. Measure the real part, then change it

Axes, seen from the BACK of the frame in landscape: x to the right, y up, z towards you.
Zero is the middle of the screen, on the front of its glass. So the front of the frame has
z below zero. The screen goes in turned by 180 degrees compared with Waveshare's drawing of
its back, so its two sockets are on the right. In portrait the +x side, with the USB-C
plug, is down.
"""
import math as _math

# === Things you buy ================================================================

# --- Screen: Waveshare 10.1-DSI-TOUCH-A ----------------------------------------------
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
SCREEN_THREAD = 4.2                 # SOURCE depth of those threads
POST_D = 5.0                        # SOURCE
POST_CORNER_X = (111.83, -106.27)   # SOURCE
POST_CORNER_Y = 66.5                # SOURCE
POST_MIDDLE_X = (41.78, -16.22)     # SOURCE
POST_MIDDLE_Y = 24.5                # SOURCE
SCREEN_RIBBON = (71.03, 19.3)       # DERIVED ribbon socket. It stands upright, the cable leaves it towards the back
SCREEN_POWER = (71.03, -24.7)       # DERIVED two-wire 5 V socket
SCREEN_SOCKET_Z = 10.1              # SOURCE open end of the ribbon socket
SCREEN_SLOT_X = 71.25               # SOURCE its slot. Gold comb towards the middle of the screen (photo), see NOTES.md
SCREEN_PLATE_X = (64.0, 111.5)      # SOURCE raised plate on the metal back, with a hole for each socket
SCREEN_PLATE_Y = (-38.5, 39.0)      # SOURCE
SCREEN_PLATE_Z = 9.25               # SOURCE
SCREEN_RIDGE_X = 92.5               # SOURCE two ridges in the metal back, from -x to +x
SCREEN_RIDGE_Y = (55.5, 61.8)       # SOURCE above and below the middle
SCREEN_RIDGE_Z = 8.30               # SOURCE

# --- Main board: Waveshare ESP32-P4-WIFI6, WITHOUT pin headers -------------------------
# All from Waveshare's 3D model and drawing. Own axes: Y runs along the board from the
# antenna end (0) to the USB-C end, X across it, Z up from the component side.
BOARD_L = 71.06         # SOURCE
BOARD_W = 21.00         # SOURCE
BOARD_PCB_T = 1.60      # SOURCE
BOARD_USB_END = 72.40   # SOURCE the USB-C socket sticks out 1.3 past the board
BOARD_USB_Z = 1.60      # DERIVED middle of the USB-C socket above the component side
BOARD_TOP_T = 4.70      # SOURCE tallest part on the component side
BOARD_BOTTOM_T = 3.30   # SOURCE tallest part on the underside, the speaker socket
BOARD_FREE_EDGE = 1.40  # SOURCE the soldered parts start this far from the long edges
BOARD_RIBBON_Y = 48.78  # SOURCE display socket. The cable leaves it straight up
BOARD_RIBBON_Z = 4.10   # SOURCE height of that socket
BOARD_SLOT_Y = 48.95    # SOURCE its slot. Gold comb towards the USB-C end (photo), see NOTES.md
BOARD_POWER_Y = 21.20   # SOURCE 4-pin USB socket, which also gives 5 V
BOARD_CHIP_Y = 40.75    # SOURCE middle of the main chip, on the underside. It gets warm
CARD_MOUTH_Y = 60.96    # SOURCE the card slides out of here towards the USB-C end
CARD_SLOT_X = (4.80, 16.20)   # SOURCE on the underside
CARD_SLOT_T = 2.65      # SOURCE how far the slot stands off the underside
CARD_L = 15.0           # SOURCE microSD size
CARD_INSERTED = 5.2     # GUESS  how much of the card is inside the slot

# --- Cables ----------------------------------------------------------------------------
RIBBON_L = 200.0        # SOURCE "FFC 22PIN cable ~200mm", comes with the screen
RIBBON_W = 12.0         # GUESS  22 wires at 0.5 plus the edges
RIBBON_T = 0.3          # GUESS
RIBBON_R = 2.5          # CHOICE smallest bend. Waveshare says not to fold it
RIBBON_END = 3.0        # GUESS  stiff end that stands out of each socket
RIBBON_AIR = 0.1        # CHOICE the cable needs this much air on both sides
RIBBON_X1 = 88.0        # CHOICE middle of the first loop, beside its socket
RIBBON_UNDER = 20.0     # CHOICE length from the second loop to the bend into the board
RIBBON_LOW_Z = 2.4      # CHOICE height of the cable under the board
POWER_L = 150.0         # SOURCE "MX1.25 2PIN to MX1.25 4PIN cable ~150mm", comes with the screen
PLUG_L = 24.0           # GUESS  stiff part of a straight USB-C plug outside the socket
PLUG_W = 12.0           # GUESS
PLUG_T = 7.0            # GUESS
CABLE_D = 4.0           # GUESS  thickness of a USB-C cable
CABLE_R = 18.0          # CHOICE the USB-C cable is never bent tighter than this

# --- Screws: M2.5 x 12 with a pan head, all the same ------------------------------------
SCREW_L = 12.0        # CHOICE
SCREW_HOLE = 3.2        # CHOICE 0.35 of play on each side, so a print that is a little off still lines up with the posts
SCREW_HEAD_D = 5.0      # SOURCE ISO 7045
SCREW_HEAD_T = 2.1      # SOURCE ISO 7045

# === The frame =======================================================================
PRINT_BED = 220.0       # SOURCE docs/spec.md, BD1
WINDOW_OVERLAP = 1.0    # CHOICE the frame hides this much of the picture on each side
LEAN = 15.0             # CHOICE degrees that the standing frame leans back. The sides slope the same
BORDER = 34.5           # CHOICE visible width of the frame around the picture, on all four sides

# How far back things are, z
FRONT_Z = -7.0          # CHOICE front of the frame
FOOT_Z = -4.5           # CHOICE from here to the back the sides slope inwards
LIP_Z = -0.2            # CHOICE the frame stays this far in front of the glass, so nothing presses on it
GUIDE_Z = 0.6           # CHOICE small step that keeps the glass in the middle
TAB_Z = 10.9            # CHOICE the side rails reach over the screw posts here
TAB_T = 6.6             # CHOICE
BACK_IN_Z = 17.5        # CHOICE inside of the back
BACK_T = 2.5            # CHOICE
RIM_Z = 22.5            # CHOICE the rails end here. On a wall this leaves air behind the back

# Cross-section of the rails, measured from the outside edge inwards
WALL = 2.5              # CHOICE outer wall
WALL_THIN = 1.7         # CHOICE outer wall behind the board tray
EDGE_CUT = 2.0          # CHOICE slope on the outer edge at the front, steep enough to print on the bed
BEAD = 9.0              # CHOICE width of the raised outer band
BEAD_Z = -6.2           # CHOICE small step after it
COVE_END = 18.5         # CHOICE the hollow curve ends here
COVE_R = 13.0           # CHOICE its radius
COVE_Z = -3.7           # CHOICE
SEAM = 20.0             # CHOICE here the light inner edge starts. Swap the filament at this line
INNER_Z = -3.0          # CHOICE front of the light inner edge
BEVEL = 1.8             # CHOICE slope at the very inside

# Corners: the side rails have a tongue that goes into a pocket of the top and bottom rail
MITRE_GAP = 0.06        # CHOICE taken off each slanted end
TONGUE_T1 = 5.0         # CHOICE from the outside edge
TONGUE_T2 = 19.0        # CHOICE
TONGUE_Z1 = -1.8        # CHOICE
TONGUE_Z2 = 2.2         # CHOICE
TONGUE_END = 31.0       # CHOICE how far it reaches, from the outside edge of the side rail
TONGUE_PLAY = 0.15      # CHOICE on each side
POCKET_WALL = 2.0       # CHOICE plastic around the pocket
ROOF = 45.0             # CHOICE the pocket ends in a roof this steep on the printer, in degrees. A flat end would hang in the air

# What holds screen and back
GLASS_GAP = 0.4         # CHOICE play around the glass
TAB_W = 12.0            # CHOICE
TAB_REACH = 4.5         # CHOICE past the middle of the screw
REST_T = 13.0           # CHOICE fins that the back lies on reach this far in
REST_W = 2.4            # CHOICE
REST_TOP = (-100.0, -63.0, -26.0, 33.0, 92.0)   # CHOICE x of each fin. One sits under the joint of the back
REST_BOTTOM = (-100.0, -63.0)   # CHOICE
REST_SIDE = (-38.0, 0.0, 38.0)  # CHOICE y of each fin in both side rails

# Air and cable openings in the edge that touches the wall
VENT_Z = 20.1           # CHOICE
VENT_W = 36.0           # CHOICE
VENT_AT = 46.0          # CHOICE middle of each, from the middle of the rail
CABLE_DOWN_X = (101.0, 118.0)    # CHOICE gap in the bottom rail, for a frame that hangs in landscape
CABLE_DOWN_Z = 11.0    # CHOICE
CABLE_SIDE_W = 9.0      # CHOICE gap in the side rail, for a frame that hangs in portrait
CABLE_SIDE_Z = 16.0   # CHOICE

# --- Board tray, lies in the bottom rail ------------------------------------------------
BOARD_X = -10.0         # CHOICE x of the antenna end
BOARD_Y = -93.1         # CHOICE y of its lower long edge
BOARD_Z = 12.1           # CHOICE z of the component side, which faces the front
BOARD_PLAY = 0.25       # CHOICE around the board
TRAY_Z = 0.7            # CHOICE
TRAY_FLOOR = 1.2        # CHOICE
TRAY_END = 1.6          # CHOICE thickness of the end walls
TRAY_LEDGE = 1.3        # CHOICE how far the board rests on the walls. Less than BOARD_FREE_EDGE
TRAY_LEDGE_UP = 1.0     # CHOICE the same beside the screen. Narrower, so a board pushed up by BOARD_PLAY keeps its parts off the wall
TRAY_SIDE_Y = -94.35    # CHOICE outside of its lower wall
TRAY_GLASS_Y = -73.9    # CHOICE stays clear of the glass
TRAY_METAL_Y = -72.75   # CHOICE stays clear of the metal back
TRAY_WALL = 2.0         # CHOICE thickness of the wall beside the screen, in its lower part
TRAY_WALL_Z = 5.9       # CHOICE there it slopes back to the ledge, so it stays below the tallest part of the board and never gets thin
TRAY_OVER = 1.25        # CHOICE higher up the same wall reaches this far over the metal back instead
TRAY_OVER_Z = 6.8       # CHOICE from here, 0.2 above the metal back
TRAY_HOOK = 0.95        # CHOICE lip on the lower wall. The board hooks under it
TRAY_HOOK_Z = 13.8      # CHOICE
TRAY_TOP_Z = 17.3       # CHOICE end wall that the back presses on
TRAY_GAP = (5.0, 40.0)  # CHOICE x1, x2 of the opening for the two cables
TRAY_USB = 7.2          # CHOICE half the opening for the USB-C plug
TRAY_PLAY = 0.4         # CHOICE between tray and rail, along the rail
STOP_W = 2.4            # CHOICE ribs of the rail that keep the tray in place
STOP_Z = 6.5            # CHOICE height of the low one, below the USB-C plug

# --- Back, in two parts ------------------------------------------------------------------
BACK_GAP = 0.4          # CHOICE around the back
JOINT_PLAY = 0.12       # CHOICE taken off each side of the joint
JOINT_X1 = -26.0        # CHOICE the joint has a step, so that the two parts keep each other level
JOINT_X2 = -7.0         # CHOICE
JOINT_Y = -14.0         # CHOICE
CARD_X = 49.0           # CHOICE to the right of this the corner is open: card, plug and cable
CARD_Y = -72.5          # CHOICE
BOSS_D = 8.0            # CHOICE
RIB_T = 1.2             # CHOICE ribs that hold the board down
RIB_PLAY = 0.15         # CHOICE
RIB_X = (-4.0, 4.0, 36.0, 46.0)     # CHOICE from, to, from, to
RIB_STOP_Z = 12.4        # CHOICE the ribs reach past the edge of the board, so it cannot move up
SLOT_W = 3.0            # CHOICE slots that let heat out
SLOT_STEP = 8.0         # CHOICE
KEY_HEAD = 9.0          # CHOICE keyhole, fits a screw head up to 8.5
KEY_SLOT = 4.5          # CHOICE fits a screw up to 4
KEY_L = 10.0            # CHOICE
SLOTS_BOARD = (4.0, -82.6, 12.5, 6)     # CHOICE x of the first slot, y of the middle, length, how many. They end 2.2 before the edge
SLOTS_LOW = (3.0, -50.0, 32.0, 13)      # CHOICE
SLOTS_SIDE = (74.0, 31.0, 52.0, 7)      # CHOICE
SLOTS_TOP = (14.0, 71.0, 22.0, 8)       # CHOICE
SLOTS_LEFT = (-98.0, 50.0, 32.0, 9)     # CHOICE
KEY_TOP_Y = 70.0        # CHOICE for landscape, in the middle of the frame
KEY_SIDE_X = -108.0     # CHOICE for portrait

# --- Turning disc ------------------------------------------------------------------------
# Equally far from the table both ways, so one leg fits landscape and portrait.
HUB_X = 25.3            # CHOICE
DISC_R = 26.0           # CHOICE
DISC_GAP = 0.25         # CHOICE around the disc
DISC_OUT_Z = 21.7       # CHOICE outside of the disc, still inside the rim
DISC_IN_Z = 13.6        # CHOICE
DISC_FLOOR = 1.0        # CHOICE
DISC_EDGE = 0.4         # CHOICE slanted edge on the side that lies on the printer. A squeezed first layer still passes the hole
RING_W = 3.0            # CHOICE wall of the ring that holds the disc
RING_Z = 12.9           # CHOICE
NUB_D = 4.0             # CHOICE three nubs keep the disc from falling inwards
NUB_IN = 0.3            # CHOICE how far they reach over the disc
NUB_T = 0.5             # CHOICE
BAR_Z = 18.1            # CHOICE the hooks of the leg grip behind two bars that end here
SLIDE = 3.5             # CHOICE the leg goes in and then up by this much
HOOK_NECK = 4.5         # CHOICE
HOOK_TIP = 3.2          # CHOICE
HOOK_WIN = 8.4          # CHOICE height of the two windows
HOOK_V = (-13.2, 0.9)   # CHOICE lower edge of each window, from the middle of the disc
HOOK_PLAY = 0.15        # CHOICE
HOOK_Z = 14.9           # CHOICE
CATCH_H = 0.35          # CHOICE small ridge that keeps the leg from sliding out
CATCH_V = 10.3          # CHOICE

# --- Leg ------------------------------------------------------------------------------------
LEG_W = 40.0            # CHOICE
LEG_PLAY = 0.3          # CHOICE leg to the windows of the disc, on each side
REACH = 110.0           # CHOICE how far the leg stands behind the back
LEG_FOOT = 10.0         # CHOICE length of the foot on the table
LEG_BASE_Z = 22.0       # CHOICE
LEG_BASE_V = (-20.0, 13.0)      # CHOICE
TOE_V = 33.5            # CHOICE
TOE_T = 4.0             # CHOICE
ARM_T = 1.7             # CHOICE springy arm that makes the click
ARM_Z = 22.2            # CHOICE
ARM_ROOM = 1.5          # CHOICE how far it can bend
CLICK_V = 31.2          # CHOICE the click is this far from the middle of the disc
CLICK_Z = 18.55         # CHOICE tip of the arm while nothing pushes on it
CLICK_TIP = 0.8         # CHOICE width of the tip
CLICK_ROOT = 3.0        # CHOICE width of the ridge above the tip
CLICK_SLOPE = 1.15      # CHOICE height of its slanted tip
CLICK_W = 2.8           # CHOICE width of the grooves in the back
CLICK_D = 0.8           # CHOICE depth of the grooves
LEG_HOLE = (-17.0, 30.5, 21.0, 30.5, -62.0, 102.5)    # CHOICE corners of the hole that saves plastic: v, z three times

# --- Small fit test -------------------------------------------------------------------------
TEST_L = 35.0           # CHOICE length of the two rail ends
TEST_D = 22.5           # CHOICE
TEST_Z = 5.0            # CHOICE
TEST_W = 10.0           # CHOICE width of the slice of the leg

# === Sizes that follow from the ones above. Fusion keeps them linked =====================
LINKED = {
    "WINDOW_W": "PICTURE_W - 2 * WINDOW_OVERLAP",
    "WINDOW_H": "PICTURE_H - 2 * WINDOW_OVERLAP",
    "OUT_W": "WINDOW_W + 2 * BORDER",
    "OUT_H": "WINDOW_H + 2 * BORDER",
    "BACK_Z": "BACK_IN_Z + BACK_T",
    "BACK_EDGE": "(RIM_Z - FOOT_Z) * tan(LEAN) + WALL + BACK_GAP",      # it has to pass the narrow rim
    "BACK_X": "OUT_W / 2 - BACK_EDGE",
    "BACK_Y": "OUT_H / 2 - BACK_EDGE",
    "GUIDE_LONG": "(OUT_H - SCREEN_H) / 2 - GLASS_GAP",
    "GUIDE_SIDE": "(OUT_W - SCREEN_W) / 2 - GLASS_GAP",
    "HUB_Y": "(OUT_W - OUT_H) / 2 - HUB_X",
    "PCB_BACK_Z": "BOARD_Z + BOARD_PCB_T",
    "BOARD_MID_Y": "BOARD_Y + BOARD_W / 2",
    "BOARD_END_X": "BOARD_X + BOARD_L",
    "CARD_Z": "PCB_BACK_Z + CARD_SLOT_T / 2",
    "PLUG_X": "BOARD_X + BOARD_USB_END",
    "PLUG_Z": "BOARD_Z - BOARD_USB_Z",
    "TRAY_X1": "BOARD_X - BOARD_PLAY - TRAY_END",
    "TRAY_X2": "BOARD_END_X + BOARD_PLAY + TRAY_END",
    "DISC_RIM": "DISC_R + (BACK_IN_Z - DISC_IN_Z)",
    "NUB_AT": "DISC_RIM + NUB_D / 2 - NUB_IN",       # distance of the nubs from the middle
    "RING_R": "DISC_RIM + DISC_GAP + RING_W",
    "LEG_END_Z": "BACK_Z + REACH",
    "FLOOR_V": "0 mm - OUT_H / 2 - HUB_Y",          # the table, below the middle of the disc, at FOOT_Z
    # Ridge of the roof over each pocket. Its two sides rise at ROOF on the printer, where the rail lies tilted by LEAN.
    "ROOF_Z": "TONGUE_Z1 - TONGUE_PLAY + (TONGUE_Z2 - TONGUE_Z1 + 2 * TONGUE_PLAY) / (tan(ROOF + LEAN) * tan(ROOF + LEAN) + 1)",
    "ROOF_T": "TONGUE_T2 + TONGUE_PLAY + (ROOF_Z - TONGUE_Z1 + TONGUE_PLAY) * tan(ROOF + LEAN)",
}


def _value(expression, known):
    e = expression.replace(" mm", "").replace(" deg", "")
    return eval(e, {"__builtins__": {}, "tan": lambda a: _math.tan(_math.radians(a)),
                    "cos": lambda a: _math.cos(_math.radians(a)), "sin": lambda a: _math.sin(_math.radians(a))}, known)


def names():
    """Every size with its own name. A list such as REST_TOP becomes REST_TOP_1, REST_TOP_2 and so on."""
    out = {}
    for k, v in globals().items():
        if k.isupper() and not k.startswith("_"):
            if isinstance(v, (int, float)):
                out[k] = float(v)
            elif isinstance(v, tuple):
                out.update({f"{k}_{i + 1}": float(q) for i, q in enumerate(v)})
    return out


def value(expression):
    """Works out an expression such as 'OUT_W / 2 - BORDER'."""
    return _value(expression, names())


for _k, _e in LINKED.items():
    globals()[_k] = _value(_e, names())

if __name__ == "__main__":
    for _k, _v in names().items():
        print(f"{_k:16} {_v:9.2f}" + (f"   = {LINKED[_k]}" if _k in LINKED else ""))
