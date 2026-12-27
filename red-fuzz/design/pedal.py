"""Models the Red Fuzz pedal and renders the pictures the plugin shows.

    blender -b --factory-startup --python-exit-code 1 --python pedal.py -- OUTPUT [--scale N] [--samples N]

An OUTPUT ending in .png gives one still of the whole pedal. One ending in .zip gives everything the plugin needs:
the background, a picture of each moving part in every position, and layout.json, which says where they go.

One Blender unit is 100 of the plugin's design pixels; the origin is the middle of the 500 x 600 panel.
The pedal lies on a bench, face up (+Z), and the camera leans back a little so its front side shows.
"""

import argparse
import json
import math
import os
import sys
import tempfile
import zipfile
from dataclasses import dataclass
from typing import Protocol

import bmesh
import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

# --- Layout -----------------------------------------------------------------------------------------------------------

PANEL = (5.0, 6.0)
DESIGN_PIXELS = 100     # Per unit.
BODY_X, BODY_TOP, BODY_BOTTOM = 2.22, 1.24, -2.5     # Edges of the face.
BODY_TAPER, BODY_HEIGHT, BODY_CORNER, BODY_EDGE = 0.10, 1.15, 0.24, 0.10
KNOB_X = (-1.61, -0.805, 0.0, 0.805, 1.61)
KNOB_Y, KNOB_RADIUS, KNOB_HEIGHT = 0.42, 0.25, 0.37
KNOB_NAMES = ("SUSTAIN", "TONE", "MIDS", "TUBE", "VOLUME")
KNOB_VALUES = (0.6, 0.5, 0.5, 0.3, 0.5)
KNOB_SWEEP, KNOB_FLUTES, TICKS = 0.8 * math.pi, 14, 11
# Both fonts come with Blender, under the SIL Open Font License.
LETTERING_FONT, SYMBOL_FONT = "Inter.woff2", "NotoSansSymbols-VariableFont_wght.woff2"
NAME, NAME_Y, NAME_SIZE = "RED FUZZ", -0.72, 0.74
MAKER, MAKER_Y, MAKER_SIZE = "SJO AUDIO", -1.12, 0.145
EMBLEM, EMBLEM_X, EMBLEM_Y, EMBLEM_SIZE = "\u262d", -1.28, -1.72, 1.5     # Hammer and sickle.
LAMP_Y, SWITCH_Y = -1.44, -1.98
TUBE_Z, TUBE_RADIUS, TUBE_BASE_Y, TUBE_LENGTH = 0.58, 0.38, 1.56, 1.66
TUBE_GLOW, LAMP_GLOW = 1.0, 1.0
HEATER_EMISSION, SPILL_WATTS, LAMP_EMISSION = 40, 5, 0.9
BUTTON_TRAVEL = 0.07

# Pictures for the plugin: one for every 0.1 on the dials, and the tube from resting to fully driven.
KNOB_FRAMES = 101
TUBE_LEVELS = [float(level) for level in np.geomspace(0.12, 3.0, 7)]
JPEG_QUALITY = 92

CAMERA_LEAN, CAMERA_DISTANCE = math.radians(15), 34.0
SEGMENTS = 128


# --- Materials --------------------------------------------------------------------------------------------------------

def linear(hex_colour):
    channels = [int(hex_colour[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return (*[c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in channels], 1.0)


class Shader:
    """A Principled material, with short-cuts for the few nodes used here."""

    def __init__(self, name, **inputs):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.bsdf = self.tree.nodes["Principled BSDF"]
        for key, value in inputs.items():
            self.bsdf.inputs[key.replace("_", " ")].default_value = value

    def node(self, kind, **settings):
        node = self.tree.nodes.new(kind)
        for key, value in settings.items():
            if hasattr(node, key):
                setattr(node, key, value)
            else:
                node.inputs[key.replace("_", " ")].default_value = value
        return node

    def link(self, source, target):
        self.tree.links.new(source, target)

    def noise(self, scale, detail=2.0, stretch=(1, 1, 1)):
        place = self.node("ShaderNodeMapping")
        place.inputs["Scale"].default_value = stretch
        self.link(self.node("ShaderNodeTexCoord").outputs["Object"], place.inputs["Vector"])
        noise = self.node("ShaderNodeTexNoise", Scale=scale, Detail=detail)
        self.link(place.outputs["Vector"], noise.inputs["Vector"])
        return noise.outputs["Fac"]

    def ramp(self, source, low, high):
        ramp = self.node("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = low, high
        self.link(source, ramp.inputs["Value"])
        return ramp.outputs["Result"]

    def math(self, operation, a, b):
        node = self.node("ShaderNodeMath", operation=operation)
        for socket, value in zip(node.inputs, (a, b)):
            if isinstance(value, (int, float)):
                socket.default_value = value
            else:
                self.link(value, socket)
        return node.outputs[0]

    def mix(self, factor, a, b):
        node = self.node("ShaderNodeMix", data_type="RGBA")
        self.link(factor, node.inputs[0])
        for socket, value in ((node.inputs[6], a), (node.inputs[7], b)):
            if isinstance(value, tuple):
                socket.default_value = value
            else:
                self.link(value, socket)
        return node.outputs[2]

    def bump(self, height, strength, distance=0.01):
        bump = self.node("ShaderNodeBump", Strength=strength, Distance=distance)
        self.link(height, bump.inputs["Height"])
        self.link(bump.outputs["Normal"], self.bsdf.inputs["Normal"])

    def edge(self):
        """1 where the surface is half way between facing up and facing sideways, 0 on the flat top."""
        split = self.node("ShaderNodeSeparateXYZ")
        self.link(self.node("ShaderNodeNewGeometry").outputs["Normal"], split.inputs[0])
        up = split.outputs["Z"]
        return self.math("MULTIPLY", self.math("MULTIPLY", up, 4.0), self.math("SUBTRACT", 1.0, up))


def paint():
    s = Shader("Hammered paint", Roughness=0.36, Coat_Weight=0.5, Coat_Roughness=0.12)
    red = s.mix(s.ramp(s.noise(1.6, 5), 0.3, 0.7), linear("7c140e"), linear("961f15"))
    chipped = s.ramp(s.math("ADD", s.math("MULTIPLY", s.edge(), 0.32), s.noise(5, 9)), 0.90, 0.93)
    s.link(s.mix(chipped, red, linear("9a958c")), s.bsdf.inputs["Base Color"])
    s.link(chipped, s.bsdf.inputs["Metallic"])
    s.bump(s.noise(30, 1.0), 0.22, 0.02)
    return s.material


def ink():
    s = Shader("Screen print", Roughness=0.55)
    s.bsdf.inputs["Base Color"].default_value = linear("fbeed0")
    s.link(s.ramp(s.noise(24, 9), 0.27, 0.33), s.bsdf.inputs["Alpha"])
    return s.material


def metal(name, colour, roughness, grain=0.0, stretch=(1, 1, 1)):
    s = Shader(name, Metallic=1.0)
    s.bsdf.inputs["Base Color"].default_value = linear(colour)
    smudge = s.node("ShaderNodeMapRange")
    s.link(s.noise(6, 6), smudge.inputs["Value"])
    smudge.inputs["To Min"].default_value, smudge.inputs["To Max"].default_value = roughness * 0.7, roughness * 1.4
    s.link(smudge.outputs["Result"], s.bsdf.inputs["Roughness"])
    if grain:
        s.bump(s.noise(60, 3, stretch), grain, 0.01)
    return s.material


def bakelite():
    s = Shader("Bakelite", Roughness=0.3, Coat_Weight=0.25, Coat_Roughness=0.2)
    s.bsdf.inputs["Base Color"].default_value = linear("151414")
    s.bump(s.noise(70, 3), 0.06)
    return s.material


def glowing(name, colour, strength, base="200a04"):
    s = Shader(name, Roughness=0.4, Emission_Strength=strength)
    s.bsdf.inputs["Base Color"].default_value = linear(base)
    s.bsdf.inputs["Emission Color"].default_value = linear(colour)
    return s.material


def clear_glass():
    s = Shader("Glass", Roughness=0.0, IOR=1.47, Transmission_Weight=1.0)
    s.bsdf.inputs["Base Color"].default_value = (0.97, 0.99, 1.0, 1.0)
    # Light passes straight through for shadows, which keeps the glow clean.
    see_through, path, mix = s.node("ShaderNodeBsdfTransparent"), s.node("ShaderNodeLightPath"), s.node("ShaderNodeMixShader")
    s.link(path.outputs["Is Shadow Ray"], mix.inputs[0])
    s.link(s.bsdf.outputs[0], mix.inputs[1])
    s.link(see_through.outputs[0], mix.inputs[2])
    s.link(mix.outputs[0], s.tree.nodes["Material Output"].inputs["Surface"])
    return s.material


def getter():
    """The silvery film inside the dome, fading out towards the plates."""
    s = Shader("Getter flash", Metallic=1.0, Roughness=0.12)
    s.bsdf.inputs["Base Color"].default_value = linear("8d8f92")
    split = s.node("ShaderNodeSeparateXYZ")
    s.link(s.node("ShaderNodeTexCoord").outputs["Object"], split.inputs[0])
    s.link(s.ramp(split.outputs["Z"], TUBE_LENGTH * 0.70, TUBE_LENGTH * 0.86), s.bsdf.inputs["Alpha"])
    return s.material


def bench_wood():
    s = Shader("Bench", Roughness=0.5)
    figure, pores = s.noise(1.1, 5, (0.45, 3.2, 1)), s.noise(9, 4, (0.35, 7, 1))
    planks = s.node("ShaderNodeTexBrick", offset=0.37, Scale=1.0, Mortar_Size=0.012, Mortar_Smooth=0.3, Brick_Width=9.0, Row_Height=1.55)
    s.link(s.node("ShaderNodeTexCoord").outputs["Object"], planks.inputs["Vector"])
    planks.inputs["Color1"].default_value, planks.inputs["Color2"].default_value = (0.75,) * 3 + (1.0,), (1.25,) * 3 + (1.0,)
    planks.inputs["Mortar"].default_value = (0.05,) * 3 + (1.0,)
    wood = s.mix(s.ramp(figure, 0.35, 0.65), linear("2a1b11"), linear("4d3421"))
    wood = s.mix(s.ramp(pores, 0.52, 0.72), wood, linear("150d08"))
    tint = s.node("ShaderNodeMix", data_type="RGBA", blend_type="MULTIPLY")
    tint.inputs[0].default_value = 1.0
    s.link(wood, tint.inputs[6])
    s.link(planks.outputs["Color"], tint.inputs[7])
    s.link(tint.outputs[2], s.bsdf.inputs["Base Color"])
    s.bump(s.math("SUBTRACT", s.math("MULTIPLY", pores, -0.4), planks.outputs["Fac"]), 0.5, 0.03)
    return s.material


# --- Shapes -----------------------------------------------------------------------------------------------------------

def add_mesh(name, bm, material, matrix=Matrix(), smooth=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    if smooth:
        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(38))
    thing = bpy.data.objects.new(name, mesh)
    thing.matrix_world = matrix
    bpy.context.collection.objects.link(thing)
    return thing


def skin(rings, close_ends=True):
    """Joins rings holding the same number of points into one surface."""
    bm = bmesh.new()
    loops = [[bm.verts.new(p) for p in ring] for ring in rings]
    for a, b in zip(loops, loops[1:]):
        for i in range(len(a)):
            j = (i + 1) % len(a)
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if close_ends:
        bm.faces.new(loops[0])
        bm.faces.new(loops[-1])
    return bm


def turned(profile, shape=lambda angle, height: 1.0, segments=SEGMENTS, close_ends=True):
    """Spins (radius, height) points around Z. `shape` scales the radius by angle."""
    angles = [2 * math.pi * i / segments for i in range(segments)]
    return skin([[(r * shape(a, z) * math.cos(a), r * shape(a, z) * math.sin(a), z) for a in angles] for r, z in profile], close_ends)


def rounded_rectangle(left, right, bottom, top, corner, z, steps=12):
    points = []
    for cx, cy, start in ((right - corner, top - corner, 0), (left + corner, top - corner, 90),
                          (left + corner, bottom + corner, 180), (right - corner, bottom + corner, 270)):
        for i in range(steps + 1):
            a = math.radians(start + 90 * i / steps)
            points.append((cx + corner * math.cos(a), cy + corner * math.sin(a), z))
    return points


def polygon(sides):
    """Radius of a regular polygon, as a share of its corner radius."""
    half = math.pi / sides
    return lambda a, z: math.cos(half) / math.cos((a % (2 * half)) - half)


def rounded_edge(radius, top, edge, steps=8):
    return [(radius - edge + edge * math.cos(t), top - edge + edge * math.sin(t))
            for t in (math.pi / 2 * i / steps for i in range(steps + 1))]


def at(x, y, z=BODY_HEIGHT):
    return Matrix.Translation((x, y, z))


class Part(Protocol):
    def build(self) -> None: ...


@dataclass
class Enclosure:
    paint: bpy.types.Material
    print_ink: bpy.types.Material
    steel: bpy.types.Material
    dark: bpy.types.Material

    def build(self):
        def ring(z, inset):
            grow = BODY_TAPER * (1 - z / BODY_HEIGHT) - inset
            return rounded_rectangle(-BODY_X - grow, BODY_X + grow, BODY_BOTTOM - grow, BODY_TOP + grow, BODY_CORNER + grow, z)

        rings = [ring(0.02, 0.0)]
        for i in range(9):
            a = math.pi / 2 * i / 8
            rings.append(ring(BODY_HEIGHT - BODY_EDGE + BODY_EDGE * math.sin(a), BODY_EDGE * (1 - math.cos(a))))
        add_mesh("Body", skin(rings), self.paint)

        inset, width = 0.17, 0.018
        def border(shrink, z):
            return rounded_rectangle(-BODY_X + shrink, BODY_X - shrink, BODY_BOTTOM + shrink, BODY_TOP - shrink, 0.14, z)
        add_mesh("Border", skin([border(inset, BODY_HEIGHT), border(inset, BODY_HEIGHT + 0.004),
                                 border(inset + width, BODY_HEIGHT + 0.004), border(inset + width, BODY_HEIGHT)], False), self.print_ink)

        for x in (-1, 1):
            for y, turn in ((BODY_TOP - 0.31, 20), (BODY_BOTTOM + 0.31, 65)):
                self.screw(x * (BODY_X - 0.31), y, turn + x * 13)
            # Jack sockets on the sides, level with the lettering.
            side = Matrix.Translation((x * (BODY_X + 0.04), -0.55, 0.6)) @ Matrix.Rotation(x * math.pi / 2, 4, "Y")
            add_mesh("Jack nut", turned([(0.2, 0), (0.2, 0.09), (0.17, 0.11)], polygon(6), 96), self.steel, side)
            add_mesh("Jack barrel", turned([(0.13, 0.1), (0.13, 0.2), (0.115, 0.215), (0.08, 0.215), (0.08, 0.1)]), self.steel, side)

    def screw(self, x, y, degrees):
        add_mesh("Screw", turned([(0.075, 0), (0.073, 0.012), (0.055, 0.028), (0.025, 0.036)]), self.steel, at(x, y))
        for extra in (0, 90):
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Diagonal((0.085, 0.017, 0.012, 1)))
            add_mesh("Screw slot", bm, self.dark, at(x, y, BODY_HEIGHT + 0.0325) @ Matrix.Rotation(math.radians(degrees + extra), 4, "Z"))


@dataclass
class Lettering:
    ink: bpy.types.Material

    def write(self, text, x, y, size, weight=0.0, spacing=1.0, lift=0.003, font=LETTERING_FONT):
        if weight:
            self.write(text, x, y, size, 0.0, spacing, lift / 2, font)     # Thickening thins the bar of an A; this copy fills it.
        curve = bpy.data.curves.new(text, "FONT")
        curve.body, curve.size, curve.space_character = text, size, spacing
        curve.font = load_font(font)
        curve.align_x, curve.align_y = "CENTER", "CENTER"
        curve.offset, curve.extrude = weight * size, 0.002
        curve.materials.append(self.ink)
        thing = bpy.data.objects.new(text, curve)
        thing.matrix_world = at(x, y, BODY_HEIGHT + lift)
        bpy.context.collection.objects.link(thing)

    def build(self):
        self.write(NAME, 0, NAME_Y, NAME_SIZE, 0.022, 1.06)
        self.write(MAKER, 0, MAKER_Y, MAKER_SIZE, 0.012, 1.45)
        self.write(EMBLEM, EMBLEM_X, EMBLEM_Y, EMBLEM_SIZE, font=SYMBOL_FONT)
        for x, name in zip(KNOB_X, KNOB_NAMES):
            self.write(name, x, KNOB_Y - 0.60, 0.165, 0.02, 1.12)
            for i in range(TICKS):
                turn = KNOB_SWEEP - 2 * KNOB_SWEEP * i / (TICKS - 1)
                major = i % 5 == 0
                length = 0.075 if major else 0.045
                bm = bmesh.new()
                bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Diagonal((0.02 if major else 0.012, length, 0.008, 1)))
                direction = at(x, KNOB_Y) @ Matrix.Rotation(turn, 4, "Z")
                add_mesh("Tick", bm, self.ink, direction @ Matrix.Translation((0, KNOB_RADIUS + 0.07 + length / 2, 0)), False)
                if major:
                    p = direction @ Vector((0, KNOB_RADIUS + 0.225, 0))
                    self.write(str(i), p.x, p.y, 0.125, 0.02)


def knob_pose(x, value):
    return at(x, KNOB_Y, BODY_HEIGHT + 0.012) @ Matrix.Rotation(KNOB_SWEEP * (1 - 2 * value), 4, "Z")


@dataclass
class Knob:
    x: float
    value: float
    body: bpy.types.Material
    line: bpy.types.Material

    def build(self):
        pose = knob_pose(self.x, self.value)
        r, h = KNOB_RADIUS, KNOB_HEIGHT

        def fluted(angle, z):
            grip = min(max((z - 0.07) / 0.02, 0), 1) * min(max((h - 0.005 - z) / 0.05, 0), 1)
            return 1 - 0.075 * grip * (0.5 + 0.5 * math.cos(KNOB_FLUTES * angle)) ** 2

        profile = [(r, 0), (r, 0.055), (r * 0.985, 0.07), (r * 0.93, 0.072), (r * 0.925, 0.09), (r * 0.87, h - 0.06)]
        profile += [(px, pz) for px, pz in rounded_edge(r * 0.86, h, 0.035)]
        profile += [(r * 0.66, h), (r * 0.62, h - 0.012), (r * 0.3, h - 0.018), (0.01, h - 0.02)]
        add_mesh("Knob", turned(profile, fluted, 280), self.body, pose)

        # The pointer runs over the top and down the front of the grip.
        w = 0.017
        path = [(0.07, h - 0.012), (r * 0.62, h - 0.006), (r * 0.67, h + 0.004), (r * 0.76, h + 0.004), (r * 0.84, h - 0.008),
                (r * 0.88, h - 0.04), (r * 0.945, 0.09), (r * 1.0, 0.062), (r * 1.008, 0.05), (r * 1.008, 0.01)]
        bm = bmesh.new()
        rows = [(bm.verts.new((-w, y, z)), bm.verts.new((w, y, z))) for y, z in path]
        for a, b in zip(rows, rows[1:]):
            bm.faces.new((a[0], a[1], b[1], b[0]))
        add_mesh("Pointer", bm, self.line, pose)


@dataclass
class Lamp:
    chrome: bpy.types.Material
    lens: bpy.types.Material

    def build(self):
        add_mesh("Bezel", turned([(0.125, 0), (0.125, 0.02), (0.11, 0.05), (0.088, 0.055), (0.08, 0.02)]), self.chrome, at(0, LAMP_Y))
        dome = [(0.078 * math.cos(t), 0.03 + 0.075 * math.sin(t)) for t in (math.pi / 2 * i / 12 for i in range(12))]
        add_mesh("Lens", turned(dome), self.lens, at(0, LAMP_Y))


@dataclass
class Footswitch:
    chrome: bpy.types.Material
    steel: bpy.types.Material

    def build(self):
        here = at(0, SWITCH_Y)
        add_mesh("Washer", turned([(0.315, 0), (0.315, 0.018), (0.305, 0.025), (0.2, 0.025)]), self.steel, here)
        add_mesh("Nut", turned([(0.27, 0.025), (0.275, 0.04), (0.275, 0.12), (0.25, 0.14), (0.18, 0.14)], polygon(6), 180), self.steel, here)
        thread = [(0.178 if i % 2 else 0.165, 0.13 + 0.0125 * i) for i in range(11)]
        add_mesh("Collar", turned(thread + [(0.14, 0.26)]), self.steel, here)
        button = [(0.128, 0.2), (0.128, 0.36)] + [(0.172 * math.cos(t), 0.40 + 0.055 * math.sin(t))
                                                  for t in (math.pi * (i / 24 - 0.25) for i in range(2, 18))]
        add_mesh("Button", turned(button), self.chrome, here)


@dataclass
class Tube:
    glass: bpy.types.Material
    getter: bpy.types.Material
    plate: bpy.types.Material
    mica: bpy.types.Material
    heater: bpy.types.Material
    steel: bpy.types.Material
    socket: bpy.types.Material

    def build(self):
        # Built upright along Z, then laid down to point away from the pedal.
        lay = Matrix.Translation((0, TUBE_BASE_Y, TUBE_Z)) @ Matrix.Rotation(-math.pi / 2, 4, "X")
        r, length = TUBE_RADIUS, TUBE_LENGTH

        def envelope(gap):
            shoulder = length * 0.80
            dome = [((r - gap) * math.cos(t) ** 0.8, shoulder + (length * 0.155 - gap) * math.sin(t))
                    for t in (math.pi / 2 * i / 20 for i in range(18))]
            tip = [] if gap else [(0.062, length * 0.957), (0.045, length * 0.985), (0.026, length * 1.02), (0.004, length * 1.035)]
            return [(r - gap, 0.02 + gap)] + dome + tip

        outer, inner = envelope(0.0), envelope(0.022)
        shell = turned(outer)
        hollow = turned(inner)
        add_mesh("Glass", shell, self.glass, lay)
        inside = add_mesh("Glass inside", hollow, self.glass, lay)
        inside.data.flip_normals()
        add_mesh("Getter flash", turned(envelope(0.026)[1:], close_ends=False), self.getter, lay)

        low, high = length * 0.17, length * 0.68
        for z in (low, high):
            add_mesh("Mica", turned([(r * 0.86, z), (r * 0.86, z + 0.012)], lambda a, _: 1 - 0.05 * (math.cos(10 * a) > 0.3)), self.mica, lay)
        for x in (-0.142, 0.142):
            here = lay @ Matrix.Translation((x, 0, 0))
            bottom, top = low + 0.05, high - 0.04
            steps = 40
            profile = []
            for i in range(steps + 1):
                share = i / steps
                rib = 0.008 if any(abs(share - c) < 0.03 for c in (0.12, 0.5, 0.88)) else 0.0
                profile.append((0.115 + rib, bottom + (top - bottom) * share))
            squarish = lambda a, _: 1 / (abs(math.cos(a)) ** 5 + abs(math.sin(a)) ** 5) ** 0.2
            add_mesh("Plate", turned(profile, squarish), self.plate, here)
            add_mesh("Cathode", turned([(0.03, low - 0.045), (0.03, high + 0.07)], segments=24), self.heater, here)
            for side in (-0.075, 0.075):
                add_mesh("Grid post", turned([(0.009, low - 0.06), (0.009, high + 0.09)], segments=16), self.steel, here @ Matrix.Translation((side, 0.0, 0)))
        for i in range(9):
            a = 2 * math.pi * (i + 0.5) / 10
            add_mesh("Lead", turned([(0.01, 0), (0.01, low)], segments=12), self.steel,
                     lay @ Matrix.Translation((0.2 * math.cos(a), 0.2 * math.sin(a), 0)))
        ring = [(0.11 + 0.01 * math.cos(b), 0.01 * math.sin(b)) for b in (2 * math.pi * i / 10 for i in range(11))]
        add_mesh("Getter ring", turned([(p, q + high + 0.13) for p, q in ring], close_ends=False), self.steel, lay)

        add_mesh("Shield base", turned([(0.36, -0.40), (0.42, -0.38), (0.42, -0.12), (0.405, -0.11), (0.405, -0.09), (0.42, -0.08)] + rounded_edge(0.42, 0.07, 0.025) + [(0.392, 0.07), (0.388, 0.0)]),
                 self.steel, lay)
        add_mesh("Socket", turned([(0.388, -0.02), (0.385, 0.03), (0.05, 0.03)]), self.socket, lay)


@dataclass
class Bench:
    wood: bpy.types.Material

    def build(self):
        bm = bmesh.new()
        bmesh.ops.create_grid(bm, size=14)
        add_mesh("Bench", bm, self.wood)


# --- Scene ------------------------------------------------------------------------------------------------------------

def blender_data(*path):
    return os.path.join(bpy.utils.system_resource("DATAFILES"), *path)


def load_font(file):
    path = blender_data("fonts", file)
    return next((f for f in bpy.data.fonts if f.filepath == path), None) or bpy.data.fonts.load(path)


def add_light(name, position, aim, size, watts, colour="ffffff"):
    light = bpy.data.lights.new(name, "AREA")
    light.shape, light.size, light.size_y, light.energy = "RECTANGLE", *size, watts
    light.color = linear(colour)[:3]
    thing = bpy.data.objects.new(name, light)
    thing.location = position
    # Long side along Y, so reflections run parallel to the tube.
    back = (Vector(position) - Vector(aim)).normalized()
    side = Vector((0, 1, 0)).cross(back).normalized()
    thing.rotation_euler = Matrix((side, back.cross(side), back)).transposed().to_euler()
    bpy.context.collection.objects.link(thing)
    return thing


def aim_only_at(light, wanted):
    """Lets a light reach only the objects whose material passes `wanted`."""
    group = bpy.data.collections.new(light.name + " targets")
    for thing in bpy.data.objects:
        if thing.type in ("MESH", "FONT") and wanted(thing.data.materials[0].name):
            group.objects.link(thing)
    light.light_linking.receiver_collection = group


def light_scene():
    world = bpy.data.worlds.new("Studio")
    world.use_nodes = True
    bpy.context.scene.world = world
    nodes, links = world.node_tree.nodes, world.node_tree.links
    room = nodes.new("ShaderNodeTexEnvironment")
    room.image = bpy.data.images.load(blender_data("studiolights", "world", "studio.exr"))     # CC0.
    links.new(room.outputs["Color"], nodes["Background"].inputs["Color"])
    nodes["Background"].inputs["Strength"].default_value = 0.35

    key = add_light("Key", (-4.5, 5.0, 8.0), (0, -0.4, 0.8), (3.0, 3.0), 560, "fff1e0")
    aim_only_at(key, lambda name: name != "Glass")
    overhead = add_light("Overhead", (0, -1.0, 10.0), (0, -1.0, 0.8), (7.0, 9.0), 420)
    aim_only_at(overhead, lambda name: name in ("Chrome", "Steel"))
    strip = add_light("Glass strip", (-6.5, 5.6, 4.2), (0, 5.6, 0.6), (0.5, 3.2), 70)
    aim_only_at(strip, lambda name: name == "Glass")
    for z in (TUBE_LENGTH * 0.12, TUBE_LENGTH * 0.74):
        spill = bpy.data.lights.new("Heater spill", "POINT")
        spill.energy, spill.shadow_soft_size, spill.color = SPILL_WATTS * TUBE_GLOW, 0.05, linear("ff7a2a")[:3]
        thing = bpy.data.objects.new("Heater spill", spill)
        thing.location = (0, TUBE_BASE_Y + z, TUBE_Z)
        thing.visible_camera = thing.visible_transmission = thing.visible_glossy = False
        bpy.context.collection.objects.link(thing)
    add_light("Rim", (6.0, 3.0, 3.6), (0, 0, 0.8), (0.8, 5.0), 170, "dfe9ff")
    add_light("Front fill", (0.5, -8.0, 4.5), (0, -1, 0.6), (5.0, 1.5), 90)


def add_camera():
    camera = bpy.data.cameras.new("Camera")
    camera.sensor_fit, camera.sensor_height = "VERTICAL", 24
    camera.lens = 24 * CAMERA_DISTANCE / PANEL[1]
    thing = bpy.data.objects.new("Camera", camera)
    target = Vector((0, 0, BODY_HEIGHT))
    thing.location = target + CAMERA_DISTANCE * Vector((0, -math.sin(CAMERA_LEAN), math.cos(CAMERA_LEAN)))
    thing.rotation_euler = (CAMERA_LEAN, 0, 0)
    bpy.context.collection.objects.link(thing)
    bpy.context.scene.camera = thing


def build_pedal():
    chrome, steel = metal("Chrome", "d8d9db", 0.16), metal("Steel", "a9a9a8", 0.24, 0.05)
    black = Shader("Black", Roughness=0.7)
    black.bsdf.inputs["Base Color"].default_value = linear("0a0a0a")
    mica = Shader("Mica", Roughness=0.3, Alpha=0.75)
    mica.bsdf.inputs["Base Color"].default_value = linear("b9b3a2")
    cream = Shader("Pointer paint", Roughness=0.4)
    cream.bsdf.inputs["Base Color"].default_value = linear("f1e3c2")
    print_ink, knob = ink(), bakelite()

    parts: list[Part] = [
        Bench(bench_wood()),
        Enclosure(paint(), print_ink, steel, black.material),
        Lettering(print_ink),
        *[Knob(x, value, knob, cream.material) for x, value in zip(KNOB_X, KNOB_VALUES)],
        Lamp(chrome, glowing("Lamp lens", "ff2a12", LAMP_EMISSION * LAMP_GLOW, "b01006")),
        Footswitch(chrome, steel),
        Tube(clear_glass(), getter(), metal("Plate", "4a4b4e", 0.42), mica.material,
             glowing("Heater", "ff6a1c", HEATER_EMISSION * TUBE_GLOW), steel, black.material),
    ]
    for part in parts:
        part.build()


def set_up_render(scale, samples):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    preferences = bpy.context.preferences.addons["cycles"].preferences
    preferences.compute_device_type = "METAL"
    preferences.refresh_devices()
    for device in preferences.devices:
        device.use = device.type == "METAL"
    scene.cycles.device = "GPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces, scene.cycles.transmission_bounces, scene.cycles.transparent_max_bounces = 14, 12, 16
    scene.cycles.sample_clamp_indirect = 6
    scene.render.resolution_x, scene.render.resolution_y = (round(side * DESIGN_PIXELS * scale) for side in PANEL)
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 0.3


# --- Pictures for the plugin ------------------------------------------------------------------------------------------

def named(prefix):
    return [thing for thing in bpy.data.objects if thing.name.split(".")[0] == prefix]


def turn_knobs(value):
    for prefix in ("Knob", "Pointer"):
        for thing in named(prefix):
            x = min(KNOB_X, key=lambda x: abs(x - thing.matrix_world.translation.x))
            thing.matrix_world = knob_pose(x, value)


def set_emission(material, strength):
    bpy.data.materials[material].node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = strength


def light_tube(level):
    set_emission("Heater", HEATER_EMISSION * level)
    for light in named("Heater spill"):
        light.data.energy = SPILL_WATTS * level


def set_switch(lit, pressed):
    set_emission("Lamp lens", LAMP_EMISSION * lit)
    named("Button")[0].matrix_world = at(0, SWITCH_Y, BODY_HEIGHT - BUTTON_TRAVEL * pressed)


@dataclass
class Area:
    """Part of the panel, in whole design pixels from the top left, and how softly its pictures blend into the background."""
    x: int
    y: int
    width: int
    height: int
    blend: int

    @staticmethod
    def around(point, width, height, blend):
        bpy.context.view_layer.update()
        seen = world_to_camera_view(bpy.context.scene, bpy.context.scene.camera, Vector(point))
        size = [side * DESIGN_PIXELS for side in PANEL]
        return Area(round(seen.x * size[0] - width / 2), round((1 - seen.y) * size[1] - height / 2), width, height, blend)


class Photographer:
    def __init__(self, folder, scale):
        self.folder, self.scale = folder, scale
        self.background = None

    def shoot(self, area=None):
        """Renders the panel, or just the rows holding `area`, as an array with the top row first."""
        render = bpy.context.scene.render
        render.use_border = area is not None
        if area:
            size, spare = [side * DESIGN_PIXELS for side in PANEL], 8
            render.border_min_x, render.border_max_x = max(area.x - spare, 0) / size[0], min(area.x + area.width + spare, size[0]) / size[0]
            render.border_min_y = max(1 - (area.y + area.height + spare) / size[1], 0)
            render.border_max_y = min(1 - (area.y - spare) / size[1], 1)
        render.filepath = os.path.join(self.folder, "shot.png")
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(render.filepath)
        pixels = np.empty(image.size[0] * image.size[1] * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        shot = pixels.reshape(image.size[1], image.size[0], 4)[::-1].copy()
        bpy.data.images.remove(image)
        return shot

    def crop(self, shot, area):
        n = self.scale
        window = (slice(area.y * n, (area.y + area.height) * n), slice(area.x * n, (area.x + area.width) * n))
        def ramp(length):
            steps = np.arange(length) + 0.5
            return np.clip(np.minimum(steps, length - steps) / (area.blend * n), 0, 1)
        weight = np.minimum.outer(ramp(area.height * n), ramp(area.width * n))[..., None]
        return shot[window] * weight + self.background[window] * (1 - weight)

    def save(self, pixels, name):
        height, width = pixels.shape[:2]
        image = bpy.data.images.new(name, width, height)
        image.pixels.foreach_set(pixels[::-1].astype(np.float32).ravel())
        image.file_format = "JPEG"
        image.filepath_raw = os.path.join(self.folder, name)
        image.save(quality=JPEG_QUALITY)
        bpy.data.images.remove(image)


def make_plugin_pictures(output, scale):
    knobs = {name.lower(): Area.around((x, KNOB_Y, BODY_HEIGHT + KNOB_HEIGHT / 2), 78, 78, 5) for name, x in zip(KNOB_NAMES, KNOB_X)}
    switch = Area.around((0, (LAMP_Y + SWITCH_Y) / 2, BODY_HEIGHT), 110, 132, 6)
    glow = Area(80, 0, 340, 194, 16)
    first, last = list(knobs.values())[0], list(knobs.values())[-1]
    row = Area(first.x, min(k.y for k in knobs.values()), last.x + last.width - first.x, first.height + 2, 0)
    assert glow.y + glow.height <= row.y + first.blend, "The tube's pictures would cover the knobs"

    bpy.context.scene.render.use_persistent_data = True
    with tempfile.TemporaryDirectory() as folder:
        camera = Photographer(folder, scale)
        layout = {}

        def record(name, area, frames):
            layout[name] = {"x": area.x, "y": area.y, "width": area.width, "height": area.height, "frames": frames}

        turn_knobs(0.5)
        set_switch(lit=True, pressed=False)
        light_tube(TUBE_LEVELS[0])
        camera.background = camera.shoot()
        camera.save(camera.background, "background-0.jpg")
        record("background", Area(0, 0, *[round(side * DESIGN_PIXELS) for side in PANEL], 0), 1)

        for i, level in enumerate(TUBE_LEVELS):
            light_tube(level)
            camera.save(camera.crop(camera.shoot(glow), glow), f"glow-{i}.jpg")
        light_tube(TUBE_LEVELS[0])
        record("glow", glow, len(TUBE_LEVELS))

        states = [(lit, pressed) for lit in (False, True) for pressed in (False, True)]
        for i, (lit, pressed) in enumerate(states):
            set_switch(lit, pressed)
            camera.save(camera.crop(camera.shoot(switch), switch), f"switch-{i}.jpg")
        set_switch(lit=True, pressed=False)
        record("switch", switch, len(states))

        for i in range(KNOB_FRAMES):
            turn_knobs(i / (KNOB_FRAMES - 1))
            shot = camera.shoot(row)
            for name, area in knobs.items():
                camera.save(camera.crop(shot, area), f"{name}-{i}.jpg")
        for name, area in knobs.items():
            record(name, area, KNOB_FRAMES)

        with zipfile.ZipFile(output, "w", zipfile.ZIP_STORED) as archive:
            archive.writestr("layout.json", json.dumps(layout, indent=1))
            for name in sorted(os.listdir(folder)):
                if name.endswith(".jpg"):
                    archive.write(os.path.join(folder, name), name)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output")
    parser.add_argument("--scale", type=int, default=3, help="picture pixels per design pixel")
    parser.add_argument("--samples", type=int, default=256)
    options = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    output = os.path.abspath(options.output)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    set_up_render(options.scale, options.samples)
    build_pedal()
    light_scene()
    add_camera()

    if output.endswith(".zip"):
        make_plugin_pictures(output, options.scale)
    else:
        bpy.context.scene.render.filepath = output
        bpy.ops.render.render(write_still=True)


main()
