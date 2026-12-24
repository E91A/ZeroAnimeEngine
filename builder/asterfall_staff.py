"""Public-facing residents of Asterfall. Positions use each room's local frame."""
from math import atan2, pi

from asterfall_rooms import world
from asterfall_uniforms import KIT
from za_export import ZA_CHAR_NPC, ZA_CHAR_HOST

# Each branch has its own attendant and a line about its immediate surroundings.
STAFF = {
    "bakery": ((1.342,-2.678), (
        ("Marin", "The star buns just came out.|The ones with the crooked points have apple butter inside."),
        ("Cal", "Can you smell the oranges? We grate the peel right into the dough."))),
    "tea": ((.937,-2.625), (
        ("Ren", "Jasmine for here, or roasted barley for the road?|The kettle whistles in the key of the market bell."),
        ("Asha", "Nobody orders hot tea after a climb up the Astral Steps. I keep a chilled pot ready."),
        ("Faye", "The painted tins are a calendar.|We open a new blend on the first morning of each month."))),
    "library": ((-.286,-2.609), (
        ("Ciel", "The oldest map in here has no canal.|The new one folds out to twice the size of this table."),
        ("Bryn", "Try the red bindings. A courier wrote them on his rounds above the city."))),
    "cloth": ((1.516,-.85), (
        ("Orla", "That bolt of dark blue came down from the palace.|Even the last scrap will make a fine ribbon."),
        ("Emil", "We keep the measuring tape away from the cat now. Ask me how I learned that."),
        ("Yuna", "I stitched a little pocket into every cloak. Just big enough for a train ticket."))),
    "lodge": ((-.987,-2.538), (
        ("Nell", "The quiet room is up those stairs.|Fresh sheets, a candle and a view of the old roofs."),
        ("Toma", "Leave your boots by the hearth. The guest room is up the stairs to your right."))),
    "florist": ((-.943,-1.69), (
        ("Iris", "These are dawn lilies. See the gold on the tips?|They open just before the bakery does."),
        ("Milo", "I save the last blue flowers for the station. They brighten up the ticket windows."),
        ("Estelle", "My favorite time is just after rain. Every petal catches a different color."))),
    "cafe": ((1.779,-3.421), (
        ("Sena", "Our upstairs tables look right out on Glass Quay.|Take the lift beside the door."),
        ("Dara", "Try the cold brew with the dark cherry tart. We sell out before the last train."),
        ("Finn", "A shot of espresso and a seat by the window. Best start to a late shift."))),
    "metro": ((-1.742,-3.071), (
        ("Rin", "The express stops under the big clock.|You can see the platform from the station lounge."),
        ("Ansel", "When the gate shines blue, the next train is almost here."),
        ("Pia", "Keep your ticket after the ride. The back is a little map of the canal."))),
    "pharmacy": ((1.268,-3.609), (
        ("Noel", "The clinic is upstairs. The lift display tells you which floor."),
        ("Maia", "The morning deliveries arrive by train. That is why the shelves fill up all at once."),
        ("Sol", "We take turns watching the door at night. The station staff do the same for us."))),
    "music": ((.997,-2.631), (
        ("Kira", "That record was cut upstairs in Studio B.|Listen closely and you can hear the train at the end."),
        ("Eli", "I found a first pressing of the canal waltz in the back bin this morning."),
        ("Viola", "We lend the studio to the string players on market days."))),
    "ribbon": ((1.218,-3.547), (
        ("Jae", "The yellow boxes came in today. The artist hid a tiny airship on every wrapper."),
        ("Nina", "Dawn is the busiest time. The bakers come down for their groceries before opening."),
        ("Hale", "We keep extra umbrellas by the till. The rain always starts just as my shift ends."))),
    "night": ((-1.952,-1.532), (
        ("Ruby", "We turn the lights down when the last train leaves. Then the ceiling looks like the night sky."),
        ("Tess", "The drummer from Nova plays here on her nights off."),
        ("Ace", "Tonight the opening song starts with a recording of the market clock."))),
    "motel": ((.613,-4.132), (
        ("Lucia", "Welcome to the Orbit.|Take the lift for the guest floors. R and F choose your stop."),
        ("Theo", "The last guest left a book in the lounge. I am starting to think it belongs here."),
        ("Enya", "If the train wakes you up, the cafe upstairs is already open."))),
    "gate": ((2.163,-2.099), (
        ("Asa", "That crystal keeps time for every departure board on the quay."),
        ("Luca", "I have counted seven different shades of blue in the gate tonight."),
        ("Dana", "My first job was cleaning the glass around that ring. Took me all morning."))),
    "station": ((7.38,-4.633), (
        ("Jin", "Beyond the concourse is the observatory.|You can ride its lift all the way to the telescopes."),)),
    "needle": ((-2.934,1.957), (
        ("Aster", "Step inside the lift and press E for the lookout.|On a clear day you can see the whole palace."),)),
    "palace": ((3.264,-4.807), (
        ("Regent Lio", "The crown commissioned this carpet for the first airship crew.|The stars trace their flight home."),)),
    "library_royal": ((-.993,-2.147), (
        ("Clara", "The brass circles track the months.|Their pattern is woven into the runner at your feet."),)),
    "banquet": ((-2.552,-1.697), (
        ("Alma", "The plates come from a kiln in Linden Hills. Hold one up to the light and it glows."),)),
    "armory": ((1.782,-1.064), (
        ("Kael", "The blue shields are for the gate watch. The gold ones only come out for the parade."),)),
    "archive": ((-1.137,-4.482), (
        ("Rhea", "This city once had a fourth bridge. I keep its charter in the west stack."),)),
    "chapel": ((-1.028,-3.269), (
        ("Mara", "The sun reaches the blue crystal just before the noon bell."),)),
    "embassy": ((-3.717,-2.843), (
        ("Lin", "Our guests brought a chart of the stars above their capital.|The same stars, in a different order."),)),
}

SMALL = dict(cafe=(.107,-1.145), metro=(.642,-.823), pharmacy=(.477,-1.159),
             ribbon=(.422,-1.159), music=(-.064,-.682), gate=(.402,-.718),
             night=(-.216,-.684), motel=(.213,-1.203))

WARDROBE = (("44354e","425086"), ("af6247","7c3656"), ("d4a875","256a78"),
            ("745063","344c70"), ("523535","4b715f"), ("96a5cf","624674"),
            ("ad7d56","975136"), ("46365c","605ba8"))


def attendants(sites, clips):
    branches = {}
    for location, (kind, p, _, frame, _, sx, sz, _) in enumerate(sites):
        if kind not in STAFF:
            continue
        coords, speakers = STAFF[kind]
        i = branches.get(kind, 0)
        branches[kind] = i+1
        name, line = speakers[i % len(speakers)]
        x, z = SMALL[kind] if p.d < 6 else coords
        pos = world(frame,x*sx,0,z*sz)
        rig = (location*3+i*2+3) % 4
        hair, coat = WARDROBE[(location*5+i+1) % len(WARDROBE)]
        yield dict(name=name, rig_idx=rig, pos=pos, yaw=atan2(frame[4],frame[3])+pi,
                   archetype=rig, dialogue=line, role_flags=ZA_CHAR_NPC | ZA_CHAR_HOST | KIT[kind],
                   hair_rgb=int(hair,16), coat_rgb=int(coat,16),
                   **{f"{clip}_anim_idx":rig*len(clips)+j for j,clip in enumerate(clips)})
