#!/usr/bin/env python3
"""
Zhou Xuefeng (docs/STORY.md, "Backup RAM"): the martial artist, his form in the rain, as a jo model.

    tools/zhou/zhou.obj, .mtl, .json   the model (its parts, one group per bone) and its skeleton and
                                       animation, converted by jo's own converter to cd/ZHOU.JOM
                                       (Compiler/COMMON/jo_model.py --skeleton)

Nothing here runs on the Saturn: this program does the hard work once, on the PC, and the console
only plays it back.

  - **His body**, all of it, is MakeHuman's (the user, 2026-12-02: one topology for every
    character, a slider for each shape): tools/zhou_mh/zhou.blend, made by its make_blend.py, to edit
    by hand in Blender (docs/CHARACTERS.md); its export.py poses it and writes it out, mh_body.py
    reads that. His skeleton is the body's own (MakeHuman's, measured), each point's bone from its
    skin weights (the fingers, from the knuckles, a bone of their own: a fist or an open palm); jo
    bends the skin round each joint ("SKIN" chunk) instead of folding pieces.
  - **His clothes are the body's own polygons**, not a second skin over it: what cloth covers isn't
    there, so nothing shows through and VDP1 (no z-buffer) never has two skins to sort. A thin black
    jacket, the traditional Tang suit's (the user, 2026-12-01: "a Bruce Lee thin chinese
    traditional garment"): a stand collar, frog buttons down the middle (their own small polygons,
    just in front: the only clothes laid over the body), turned-back pale cuffs, to the hip; loose
    black trousers; black cloth shoes. Short black hair. Each colour's edge on one of the base's own
    edge loops (painted across polygons, an edge comes out as a few squares).
  - **His form** is written as stances (game units from wushu's own proportions, below): where each
    foot stands, where the hips are, where the hands strike. The bones' angles come out of inverse
    kinematics here. A foot that's planted stays planted: it only moves when a step moves it (one
    foot at a time, the hips over the other first), and turning on it pivots on its heel or ball.
    make_zhou checks that, as jo will play it (the keys interpolated the way jo does), and fails if
    a planted foot drifts.
  - **His cloth** (the jacket's front: it lags the chest a little) is simulated here, at 60 Hz, and
    baked into the animation as a bone of its own. Real cloth, for nothing at run time (the Chain
    simulation, for hanging cloth, waits for a garment that has some). Checked too: no cloth bone
    may jerk between two keys.
  - **The light** is jo's (`jo_light 1` in the MTL): each polygon by its normal, every frame. jo adds
    it to each colour channel (5 bits), from 16 darker to 15 brighter, and clamps (jo's 3d.c,
    jo_3d_apply_light): so his colours are about half bright, and a face turned from the lamp goes
    to black.

Conventions (jo_model.py's): OBJ axes, Y up, the model faces -Z; his right is +X. A bone turns
about its pivot by angles X, then Y, then Z of its parent (degrees: R = Rz Ry Rx, as jo's sample
guard_view.py does). Units are the game's (a unit's ~2.3 cm: Zhou's eye is ~74 up).

The stances (wushu: Wikipedia, "Wushu stances"; flashmavi.com's pages on each), a shoe ~11 units:
  - bow (gong bu): feet ~3 shoe lengths apart in a line, the front foot straight ahead, the rear
    turned out ~45 degrees; the front thigh level, the rear leg straight; 70 % of the weight forward
  - horse (ma bu): feet ~3 shoe lengths apart, parallel; both thighs level; fists at the hips
  - empty (xu bu): all the weight on the back leg, its thigh near level; the front foot's toes only
  - drop (pu bu): sunk on one bent leg, the other straight out along the floor
  - crane (du li bu): one knee raised as high as it goes

Usage (from the project folder):  python tools/make_zhou.py     (then tools/zhou_view.py to look)

What's Zhou's own is here: his body's folder (tools/zhou_mh), his colours, his frog buttons, his
form. What any character needs (the model, the skeleton, the stances, the cloth, the keys, the
checks) is tools/character.py's.
"""
import os
import sys

import character

HERE = os.path.dirname(os.path.abspath(__file__))

# ---------------------------------------------------------------------------------------------
# His colours, about half bright (see above): a thin black jacket and trousers (the Tang suit, the
# kung fu films' look: the user, 2026-12-01, "a Bruce Lee thin chinese traditional garment"), its
# frog buttons and turned-back cuffs pale, black cloth shoes, black hair. Nothing of any one film's
# costume (STORY.md, "Keeping clear"): the jacket is the traditional one, ours in its details
# ---------------------------------------------------------------------------------------------
COLOURS = {   # (each a material in tools/zhou_mh/zhou.blend, or one of this program's: frog)
    'jacket': (0.07, 0.07, 0.09),  # black, a little blue (jo's light lifts it to a cool grey where lit)
    'collar': (0.07, 0.07, 0.09),  # the stand collar: the neck's lowest polygons (zhou.blend)
    'frog': (0.62, 0.60, 0.55),    # the frog buttons: pale cord
    'cuff': (0.62, 0.60, 0.55),    # the sleeves' turned-back cuffs: the lining, pale
    'pants': (0.06, 0.06, 0.07),
    'shoes': (0.03, 0.03, 0.035),
    'skin': (0.52, 0.38, 0.28),
    'hair': (0.04, 0.035, 0.03),
    'brow': (0.10, 0.08, 0.07),    # the eyebrows
    'eye': (0.06, 0.05, 0.045),    # the eyes: dark (at his distance an eye is a pixel or two: its
                                   # shape is the polygon's, the lids' shade the points' round it)
    'lip': (0.36, 0.20, 0.16),     # the mouth (lighter at its corners: shade_points)
}
DUAL = set()       # (cloth with no thickness, drawn from both sides: none now, the clothes are the body)
SORT_MIN = {'frog', 'eye', 'brow'}   # laid just over the body: sorted on their nearest point, drawn after it
# Not lit: jo's light adds the same to each channel, so lit, a dark eye under the lamp came out grey
# (the skin round it lit too: no contrast left). Unlit they stay dark; the skin round them darkens
# as he turns from the lamp, down to them. The hair too: lit, black hair under the lamp came out
# grey, an old man's; unlit it stays black, its shape the silhouette's
UNLIT = {'eye', 'brow', 'hair'}
MARKS = {'eye', 'brow', 'lip'}   # the face's marks: its own polygons, with points of their own

# His body (tools/zhou_mh: made by its make_blend.py, edited in Blender, written by its export.py),
# measured, before anything else
# (ZHOU_MH_OUT: another export of it, to try an edit without touching his: docs/CHARACTERS.md)
character.setup(os.environ.get('ZHOU_MH_OUT', os.path.join(HERE, 'zhou_mh', 'out')),
                {'colours': COLOURS, 'unlit': UNLIT, 'marks': MARKS, 'sort_min': SORT_MIN, 'dual': DUAL})
from character import *   # noqa: E402 (the stances' words: Form, SHOE, LOW, facing... and his joints, J)

# The frog buttons: six, evenly from under the collar down to above the hem, each FROG_W across
FROGS = tuple(J['neck'][1] - 3.5 - k * (J['neck'][1] - J['hips'][1] - 6.0) / 5.0 for k in range(6))
FROG_W, FROG_H = 1.8, 0.55


def build_form():
    """Our own form, from the basic movements of Shaolin long fist (chang quan): it travels to his
    right along a line, turns, and comes back to where it began (the user, 2026-11-30: "Base moves
    on Shaolin Kung fu ... Moves need more expression, use my space"). Expression: he looks before
    he turns, winds up before he strikes, strikes fast and holds, breathes in the stances"""
    F = Form()
    home_r, home_l = np.array((2.8, ANKLE_Y, 0.0)), np.array((-2.8, ANKLE_Y, 0.0))
    START_X = -82.0   # (his line runs from here 170 to his right and back: centred on his spot)
    home_r[0] += START_X
    home_l[0] += START_X
    # Fists chambered at the hips, palms up: held against the body (F.held), CH_U up from the hips (his
    # waist), CH_R out to the side (his torso's half width there and half a fist: character.py's
    # chamber_side), so they rest against it whatever the stance
    CH_U = 5.0
    CH_R = chamber_side(CH_U)

    def fist_side(sign):   # (sign: +1 his right, -1 his left)
        return F.held(-1.0, CH_R * sign, CH_U)
    fist_r = lambda: fist_side(1.0)
    fist_l = lambda: fist_side(-1.0)
    # The ways a palm looks (palm_: forward, right, up in his frame), and the hands' shapes
    UP, DOWN, AHEAD = (0, 0, 1.0), (0, 0, -1.0), (1.0, 0, 0)
    IN = {'r': (0, -1.0, 0), 'l': (0, 1.0, 0)}
    FIST, OPEN, RELAXED, HOOK = 1.0, 0.0, 0.3, 0.55
    chambered = dict(palm_r=UP, palm_l=UP, grip_r=FIST, grip_l=FIST, wrist_r=0.0, wrist_l=0.0)

    def punch(s):    # a fist driven out, turning over on the way: palm down
        return {'palm_' + s: DOWN, 'grip_' + s: FIST, 'wrist_' + s: 0.0}

    def kick_pitch(rise):
        # A kicking foot pointed (the instep's kick): 50 degrees past square to its shin, toward the
        # shin's line. fpitch is in the world (+ toes down), so it follows the leg's own rise: a
        # leg kicked up 40 degrees with the toes pitched 50 down had its foot bent 160 against its
        # shin (joint_report, 2026-12-03)
        return -(rise + 40.0)

    def chamber(s):  # a fist back at the hip, palm up
        return {'palm_' + s: UP, 'grip_' + s: FIST, 'wrist_' + s: 0.0}

    def palm(s, bend=80.0):   # a palm strike: the hand bent back, fingers up, the heel of the hand forward
        return {'palm_' + s: DOWN, 'grip_' + s: OPEN, 'wrist_' + s: bend}
    F.set(hips=(START_X, 41.8, 0.0), yaw=0.0, pitch=0.0, roll=0.0, waist=(0.0, 0.0), chest=(0.0, 0.0),
          head=(0.0, 16.0), foot_r=home_r, foot_l=home_l, fyaw_r=0.0, fyaw_l=0.0, fpitch_r=0.0, fpitch_l=0.0,
          knee_r=None, knee_l=None, elbow_r=None, elbow_l=None, wrist_r=0.0, wrist_l=0.0,
          twist_r=0.0, twist_l=0.0, grip_r=RELAXED, grip_l=RELAXED, palm_r=IN['r'], palm_l=IN['l'])
    F.set(hand_r=F.at(0.4, 10.6, 38.5), hand_l=F.at(0.4, -10.6, 38.5))
    F.key(0.0)

    # 1. Stillness in the rain, head bowed; he breathes; then looks up
    F.key(1.6, hips=F.hips_over(0.5, 41.4))
    F.key(1.2, hips=F.hips_over(0.5, 41.8), head=(0.0, 0.0))
    # 2. Ready: the fists snap to the hips; the head snaps right (where he'll go)
    F.key(0.35, 'snap', hand_r=fist_r(), hand_l=fist_l(), chest=(0.0, -3.0), **chambered)
    F.key(0.5, head=(0.0, 0.0))
    F.key(0.22, 'snap', head=(-70.0, 0.0))
    F.key(0.7)
    # 3. The salute (bao quan): the right fist into the left palm before the chest, looking ahead
    salute = dict(palm_r=DOWN, grip_r=FIST, wrist_r=0.0, palm_l=DOWN, grip_l=OPEN, wrist_l=85.0)
    F.key(0.5, head=(0.0, 0.0), hand_r=F.at(11.0, 0.6, 58.0), hand_l=F.at(11.8, -1.0, 58.6),
          elbow_r=(1, -0.5, 0.4), elbow_l=(-1, -0.5, 0.4), **salute)
    F.key(0.9)
    F.key(0.3, 'snap', hand_r=fist_r(), hand_l=fist_l(), elbow_r=None, elbow_l=None, **chambered)
    # 4. Into the horse stance: weight onto the left, the right foot steps out to its right, then
    #    he sinks, thighs level
    F.key(0.35, hips=F.hips_over(1.0, 41.0))
    F.step('r', F.at(0, 3 * SHOE, 0, base=F.p['foot_l']), 0.45, fyaw=0.0)
    F.key(0.55, hips=F.hips_over(0.5, LOW + 1.0), knee_r=(1.0, 0.2, -1.0), knee_l=(-1.0, 0.2, -1.0),
          hand_r=fist_r(), hand_l=fist_l())
    F.key(0.3)
    # 5. Punches from the horse stance (chong quan), toward you: right, left, right (with a shout:
    #    the last held). Each one the hip and the chest turn behind it; the other fist back
    for i, (s, o) in enumerate((('r', 'l'), ('l', 'r'), ('r', 'l'))):
        sg = 1.0 if s == 'r' else -1.0
        kw = {'hand_' + s: F.at(26.0, 0.6 * sg, LOW + 31.0), 'hand_' + o: fist_side(-sg),
              'chest': (-14.0 * sg, 0.0), 'hips': F.hips_over(0.5, LOW), **punch(s), **chamber(o)}
        F.key(0.07 if i else 0.25, **({} if i else {'chest': (8.0, 0.0)}))   # (the first: a wind-up)
        F.key(0.13, 'snap', **kw)
        F.key(0.55 if i == 2 else 0.2)
    F.key(0.35, hand_r=fist_r(), hand_l=fist_l(), chest=(0.0, 0.0),
          **chambered)

    def travel(sign):
        """Down the line and back: sign +1 to his right as he first stood (+X), -1 back. From the
        horse stance, facing you: turn into the bow stance, kick and step through twice, the empty
        stance, the drop stance, and a jumping kick; ending in the horse stance facing you again"""
        lead, rear = ('r', 'l') if sign > 0 else ('l', 'r')
        ls = 1.0 if lead == 'r' else -1.0
        yaw = -90.0 * sign      # facing along the line (+X: yaw -90)
        # Look first, then turn into the bow stance: the lead foot turns to point down the line (on
        # its heel), the rear foot turns in (on its heel: 45 out), the hips swing round and forward
        F.key(0.25, 'snap', head=(-80.0 * sign, 0.0))
        F.pivot(lead, yaw, 'heel', 0.28, yaw=yaw, head=(-30.0 * sign, 0.0), hips=F.hips_over(0.5, LOW + 3.0))
        F.pivot(rear, out_yaw(rear, yaw), 'heel', 0.18, head=(0.0, 0.0))
        ll = 0.0 if lead == 'r' else 1.0
        F.key(0.25, hips=F.hips_over(ll * 0.7 + (1 - ll) * 0.3, LOW + 1.0), knee_r=None, knee_l=None,
              chest=(0.0, 4.0))
        # The punch with the rear hand (it goes with the hips)
        rs = 'r' if rear == 'r' else 'l'
        kw = {'hand_' + rear: F.at(26.0, 0.0, LOW + 34.0), 'hand_' + lead: fist_side(ls),
              **punch(rear), **chamber(lead)}
        F.key(0.12, 'snap', chest=(-18.0 * -ls, 4.0), **kw)
        F.key(0.45)
        for kick in range(2):
            # A snap kick (tan tui) with the rear leg: the weight onto the front, the knee up, the
            # foot snaps out at the hips' height and back, then steps through, forward, to land as
            # the new front foot; the punch with the other hand as it lands
            back, front = (rear, lead) if kick == 0 else (lead, rear)
            bs = 1.0 if back == 'r' else -1.0
            fb = 0.0 if front == 'r' else 1.0
            F.key(0.25, hips=F.hips_over(fb, LOW + 12.0), hand_r=fist_r(),
                  hand_l=fist_l(), chest=(0.0, 0.0), **chambered)
            front_foot = F.p['foot_' + front]
            # (the kicking foot turns to point the way he kicks as it lifts: left turned out, it twisted
            # 90 degrees against the shin, near the gimbal of jo's angles, and spun between keys)
            F.key(0.16, 'snap', **{'foot_' + back: F.at(10.0, 4.0 * bs, 26.0, base=front_foot),
                                    'fpitch_' + back: 40.0, 'knee_' + back: (0.0, 1.0, 0.0), 'fyaw_' + back: yaw,
                                    'hips': F.hips_over(fb, LOW + 15.0)}, feet_ease='snap')
            # Out: the leg straight from the hip, a little above level, the foot pointed (kick_pitch);
            # held a moment (a kick seen, not a blur: at half speed too), then snapped back
            F.key(0.10, 'snap', **{'foot_' + back: F.kick(back, F.p['hips'], 8.0),
                                    'fpitch_' + back: kick_pitch(8.0)}, feet_ease='snap')
            F.key(0.08)
            F.key(0.12, **{'foot_' + back: F.at(8.0, 4.0 * bs, 24.0, base=front_foot),
                           'fpitch_' + back: 20.0})
            land = F.at(3 * SHOE, 2.5 * bs, 0, base=front_foot)
            # (the hips go forward with the foot: over the old front foot, the landing was out of
            # the leg's reach and the planted foot was dragged)
            ff = np.array((front_foot[0], 0.0, front_foot[2]))
            F.step(back, land, 0.22, fyaw=yaw, hips=ff + (np.array((land[0], 0.0, land[2])) - ff) * 0.55 +
                   np.array((0, LOW + 4.0, 0)), **{'fpitch_' + back: 0.0, 'knee_' + back: None})
            # The old front foot is now behind: it turns out on its heel (the bow stance's rear)
            F.pivot(front, out_yaw(front, yaw), 'heel', 0.12)
            bb = 0.0 if back == 'r' else 1.0
            hit = front   # (the hand on the side of the leg behind: with the hips)
            ps = 1.0 if hit == 'r' else -1.0
            F.key(0.12, 'snap', hips=F.hips_over(bb * 0.7 + (1 - bb) * 0.3, LOW + 1.0),
                  chest=(-18.0 * -ps, 4.0), **{'hand_' + hit: F.at(27.0, 0.0, LOW + 34.0),
                                                'hand_' + back: fist_side(bs),
                                                **punch(hit), **chamber(back)})
            F.key(0.5)
        # After two kicks the lead is the same side again. The empty stance: the weight back onto
        # the rear leg, sinking; the front foot draws back to its toes; the front hand a palm
        # forward, the rear a hook behind; he holds it, breathing
        front, back = lead, rear
        fb = 0.0 if back == 'r' else 1.0
        fs = 1.0 if front == 'r' else -1.0
        F.key(0.4, hips=F.hips_over(fb, LOW + 2.0, forward=-2.0), chest=(0.0, 6.0))
        F.step(front, F.at(14.0, 2.0 * fs, 0, base=F.p['foot_' + back]), 0.3, fyaw=yaw,
               **{'fpitch_' + front: 30.0})
        # (the hook, diao shou: the fingers bunched and the wrist bent down, behind him)
        F.key(0.2, 'snap', **{'hand_' + front: F.at(22.0, 0.5 * fs, LOW + 38.0), **palm(front),
                              'hand_' + back: F.at(-12.0, -6.0 * fs, LOW + 30.0), 'palm_' + back: DOWN,
                              'grip_' + back: HOOK, 'wrist_' + back: -75.0})
        F.key(0.9, hips=F.hips_over(fb, LOW + 1.0, forward=-2.0))
        # The drop stance: the front foot slides out along the line, the hips sink over the rear
        # leg to the floor; the front palm threads down along the straight leg
        F.step(front, F.at(3.2 * SHOE, 1.0 * fs, 0, base=F.p['foot_' + back]), 0.35, fyaw=yaw,
               **{'fpitch_' + front: 0.0})
        F.pivot(back, out_yaw(back, yaw, 90.0), 'heel', 0.35)
        F.key(0.6, hips=F.hips_over(fb * 0.85 + (1 - fb) * 0.15, 13.0), pitch=12.0, head=(0.0, 14.0),
              **{'knee_' + back: F.at(0, -5.0 * fs, 0) - F.ground() + np.array((0, 0.6, 0)),
                 'hand_' + front: F.at(18.0, 1.0 * fs, 14.0), 'wrist_' + front: 10.0, 'grip_' + front: OPEN,
                 'palm_' + front: DOWN,
                 'hand_' + back: F.at(-6.0, -12.0 * fs, LOW + 34.0)})
        F.key(0.7, head=(0.0, 10.0))
        # Rise forward over the front leg into the bow stance (threading palm), the rear foot
        # turning in on its heel
        F.pivot(back, out_yaw(back, yaw), 'heel', 0.2)
        F.key(0.5, hips=F.hips_over(fb * 0.3 + (1 - fb) * 0.7, LOW + 1.0), pitch=0.0, head=(0.0, 0.0),
              **{'knee_' + back: None, 'hand_' + front: F.at(26.0, 0.0, LOW + 36.0), **palm(front, 70.0),
                 'hand_' + back: fist_side(-fs), **chamber(back)})
        F.key(0.4)
        # The jumping kick (er qi jiao): the rear foot steps through, he springs off it; the other
        # knee drives up; in the air the jumping leg snaps out high and the hand slaps its foot;
        # he lands on the first, then the second, and turns to face you in the horse stance
        F.step(back, F.at(1.6 * SHOE, 2.5 * (1 if back == 'r' else -1), 0, base=F.p['foot_' + front]), 0.25,
               fyaw=yaw)
        bb = 0.0 if back == 'r' else 1.0
        F.key(0.18, hips=F.hips_over(bb, LOW + 10.0), hand_r=F.at(-4.0, 9.0, LOW + 22.0),
              hand_l=F.at(-4.0, -9.0, LOW + 22.0), palm_r=IN['r'], palm_l=IN['l'], grip_r=RELAXED,
              grip_l=RELAXED, wrist_r=0.0, wrist_l=0.0)
        drive = front
        ds = 1.0 if drive == 'r' else -1.0
        up = F.hips_over(bb, 0.0)
        F.key(0.2, 'snap', hips=up + np.array((0, 56.0, 0)) + facing(yaw)[0] * 8.0,
              **{'foot_' + drive: F.at(14.0, 4.0 * ds, 36.0, base=up), 'knee_' + drive: (0, 1.0, 0),
                 'fpitch_' + drive: 40.0, 'foot_' + back: F.at(4.0, -3.0 * ds, 12.0, base=up),
                 'hand_r': F.held(-2.0, 10.0, 24.0), 'hand_l': F.held(-2.0, -10.0, 24.0),   # (up: with him)
                 'palm_r': AHEAD, 'palm_l': AHEAD, 'grip_r': OPEN, 'grip_l': OPEN},
              feet_ease='snap')
        bs = 1.0 if back == 'r' else -1.0
        # The slap: the jumping leg swung up straight from the hip, 40 degrees above level, and its
        # hand down onto the top of its foot
        top = up + np.array((0, 58.0, 0)) + facing(yaw)[0] * 14.0
        slap = F.kick(back, top, 40.0)
        F.key(0.14, 'snap', hips=top,
              **{'foot_' + back: slap, 'fpitch_' + back: kick_pitch(40.0),
                 'knee_' + back: (0, 1.0, 0), 'foot_' + drive: F.at(12.0, 4.0 * ds, 30.0, base=up),
                 'hand_' + back: slap + np.array((0, 3.0, 0)), 'hand_' + drive: F.at(-6.0, 12.0 * ds, 70.0, base=up),
                 'palm_' + back: DOWN, 'palm_' + drive: DOWN},
              feet_ease='snap')
        landing = F.at(3.0 * SHOE, 0.0, 0, base=up)
        # The slapped leg swings down straight first, past level (its knee forward again), as he
        # drops: straight from the slap to the landing, its ankle passed close by the hip and the leg
        # folded with the knee still up, the thigh pointing nearly straight up (joint_report)
        down = top + (landing + np.array((0, 34.0, 0)) - top) * 0.45
        F.key(0.10, hips=down, **{'foot_' + back: F.kick(back, down, -35.0, 0.95), 'fpitch_' + back: kick_pitch(-35.0),
                                  'knee_' + back: None}, feet_ease='smooth')
        F.key(0.12, hips=landing + np.array((0, 34.0, 0)),
              **{'foot_' + drive: landing + facing(yaw)[1] * (5.0 * ds) + np.array((0, ANKLE_Y, 0)),
                 'foot_' + back: landing + facing(yaw)[1] * (-5.0 * ds) - facing(yaw)[0] * 6.0 + np.array((0, 12.0, 0)),
                 'fpitch_' + drive: 0.0, 'fpitch_' + back: 20.0, 'knee_' + drive: None, 'knee_' + back: None,
                 'hand_r': F.held(6.0, 12.0, 16.0), 'hand_l': F.held(6.0, -12.0, 16.0),   # (out for balance: with him as he turns)
                 'grip_r': RELAXED, 'grip_l': RELAXED})
        F.step(back, landing + facing(yaw)[1] * (-5.0 * ds) - facing(yaw)[0] * 6.0, 0.15, fyaw=yaw,
               **{'fpitch_' + back: 0.0, 'knee_' + back: None})
        # Turn to face you: both feet pivot on their balls, square, and he sinks into the horse
        # stance (a step out with the back foot for the width)
        F.key(0.3, hips=F.hips_over(0.5, 36.0), head=(0.0, 0.0))
        F.pivot('r', 0.0, 'ball', 0.45, yaw=0.0)
        F.pivot('l', 0.0, 'ball', 0.4)
        wide = 'r' if sign > 0 else 'l'
        stay = 'l' if wide == 'r' else 'r'
        F.key(0.25, hips=F.hips_over(1.0 if stay == 'l' else 0.0, 40.0))
        F.step(wide, F.at(0, (3 * SHOE) * (1 if wide == 'r' else -1), 0, yaw=0.0, base=F.p['foot_' + stay]), 0.35,
               fyaw=0.0)
        F.key(0.5, hips=F.hips_over(0.5, LOW + 1.0), knee_r=(1.0, 0.2, -1.0), knee_l=(-1.0, 0.2, -1.0),
              hand_r=fist_r(), hand_l=fist_l(),   # (held: facing you, as he is now)
              chest=(0.0, 0.0), pitch=0.0, **chambered)
        # The double punch toward you, held, breathing
        F.key(0.1, chest=(0.0, -4.0))
        F.key(0.14, 'snap', hand_r=F.at(24.0, 4.0, LOW + 30.0), hand_l=F.at(24.0, -4.0, LOW + 30.0),
              chest=(0.0, 3.0), **punch('r'), **punch('l'))
        F.key(0.9, hips=F.hips_over(0.5, LOW + 0.5))
        F.key(0.3, hand_r=fist_r(), hand_l=fist_l(),
              chest=(0.0, 0.0), **chambered)

    travel(+1)
    travel(-1)
    print('  ends at x %.1f (home %.1f), the feet %s' % (F.p['hips'][0], START_X, [round(float(F.p['foot_' + s][0]), 1) for s in 'rl']))
    # Home: the feet together where they began (the right steps in to the left, then the left
    # moves home: one at a time), the salute, the head bowed (the loop's start)
    F.key(0.35, hips=F.hips_over(0.0, 40.0), knee_r=None, knee_l=None)
    F.step('l', home_l, 0.45, fyaw=0.0)
    F.key(0.35, hips=F.hips_over(1.0, 41.0))
    F.step('r', home_r, 0.45, fyaw=0.0)
    F.key(0.4, hips=(START_X, 41.6, 0.0))
    F.key(0.5, hand_r=F.at(11.0, 0.6, 58.0), hand_l=F.at(11.8, -1.0, 58.6),
          elbow_r=(1, -0.5, 0.4), elbow_l=(-1, -0.5, 0.4), **salute)
    F.key(1.0)
    F.key(0.5, hand_r=F.at(0.4, 10.6, 38.5), hand_l=F.at(0.4, -10.6, 38.5), wrist_r=0.0, wrist_l=0.0,
          elbow_r=None, elbow_l=None, head=(0.0, 16.0), hips=(START_X, 41.8, 0.0), palm_r=IN['r'],
          palm_l=IN['l'], grip_r=RELAXED, grip_l=RELAXED)
    F.key(0.6)
    return F


def frog_buttons(m, bone):
    """The frog buttons (pankou: a knot and a loop of the same cord, pale on the dark jacket) down
    its middle, where its two halves meet edge to edge (no overlap: frogs fasten that way). Each a
    small bar across the middle, a little in front of the jacket, sorted on its nearest point; on
    the bone of the part of the body it's on (character.build_mesh's extras)"""
    out = []
    for y in FROGS:
        if nearest_owner(0.0, y) != bone:
            continue
        # (upright: all four corners at the depth of the jacket's nearest. At each corner's own
        # depth, the top one, where the collar meets the chest, lay almost flat and showed its back
        # from above: jo_model.py --check-sort's holes, 2026-12-02)
        zs = [front_of(x, y + dy) for dy in (-FROG_H / 2, FROG_H / 2) for x in (-FROG_W / 2, FROG_W / 2)]
        z = min(z for z in zs if z is not None) - 0.25
        row = [m.point((x, y + dy, z), (0, 0, -1.0)) for dy in (-FROG_H / 2, FROG_H / 2) for x in (-FROG_W / 2, FROG_W / 2)]
        out.append(('frog', [row[0], row[1], row[3], row[2]], (0, 0, -1.0)))
    return out


def main():
    build('zhou', form=build_form, extras=frog_buttons, actions_dir=os.path.join(HERE, 'zhou_mh', 'actions'),
          jom='ZHOU.JOM', argv=sys.argv)
    # His shadow's stand-in (cd/ZHOUSH.JOM), from what was just written: the same skeleton, always
    if '--no-convert' not in sys.argv:
        import make_zhou_shadow
        make_zhou_shadow.main()


if __name__ == '__main__':
    main()
