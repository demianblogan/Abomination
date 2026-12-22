# Makes a film (MP4, H.264) of the numbered pictures of a folder. Run by Record.ps1 with Blender, which has the encoder:
#   blender -b --factory-startup --python MakeFilm.py -- <folder of the pictures> <film.mp4> <frames per second> <height>
import os
import sys

import bpy

folder, film, rate, height = sys.argv[sys.argv.index("--") + 1:]
names = sorted(name for name in os.listdir(folder) if name.endswith(".png"))
picture = bpy.data.images.load(os.path.join(folder, names[0]))
width, full_height = picture.size

scene = bpy.context.scene
scene.render.fps = int(rate)
scene.render.resolution_y = int(height)
# H.264 takes even sizes only.
scene.render.resolution_x = round(width * int(height) / full_height / 2) * 2
scene.render.resolution_percentage = 100
scene.frame_start = 1
scene.frame_end = len(names)
# The colors as they are in the pictures, without the film look of Blender.
scene.view_settings.view_transform = "Standard"

editor = scene.sequence_editor_create()
strip = editor.strips.new_image("Frames", os.path.join(folder, names[0]), channel=1, frame_start=1, fit_method="FIT")
for name in names[1:]:
    strip.elements.append(name)

settings = scene.render.image_settings
if hasattr(settings, "media_type"):
    settings.media_type = "VIDEO"
settings.file_format = "FFMPEG"
scene.render.ffmpeg.format = "MPEG4"
scene.render.ffmpeg.codec = "H264"
scene.render.ffmpeg.constant_rate_factor = "HIGH"
scene.render.ffmpeg.ffmpeg_preset = "GOOD"
scene.render.filepath = film
scene.render.use_file_extension = False
bpy.ops.render.render(animation=True)
