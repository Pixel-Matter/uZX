# dmgbuild settings for the macOS release DMG: the app, an Applications link and the
# background from scripts/make_dmg_background.py, whose sizes and icon centres these match.
#
#   dmgbuild -s resources/dmg/settings.py -D app=<path to .app> -D background=<png> "<volume>" out.dmg

import os.path

application = defines["app"]  # noqa: F821 (dmgbuild passes defines)
app_name = os.path.basename(application)

format = "UDZO"
filesystem = "HFS+"
files = [application]
symlinks = {"Applications": "/Applications"}

# 1x PNG; dmgbuild adds background@2x.png beside it as the Retina image
background = defines["background"]  # noqa: F821

# Finder's window bounds take in the title bar, which covers the image's bottom 28
# points; the background keeps them empty
window_rect = ((200, 120), (640, 440))
default_view = "icon-view"
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False

icon_size = 128
text_size = 13
icon_locations = {app_name: (160, 150), "Applications": (480, 150)}
