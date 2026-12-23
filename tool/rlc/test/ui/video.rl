# RUN: rm -f %t.mp4 %t.no.mp4
# RUN: python %pyscript/play_ui.py %S/tic_tac_toe_ui.rl -i %S/.. --stdlib %stdlib --rlc rlc --video %t.mp4 --show-clicks --delay 2 --seed 3 --fps 10
# RUN: ffprobe -v error -show_entries stream=codec_name,pix_fmt,r_frame_rate -of csv %t.mp4 | FileCheck %s
# RUN: python %pyscript/play_ui.py %S/harbor/harbor_ui.rl -i %S/harbor --stdlib %stdlib --rlc rlc --video %t.mp4 --delay 1 --seed 4 --frames 25 --player 1=%S/harbor/harbor_test.py:last
# RUN: ffprobe -v error -count_frames -show_entries stream=nb_read_frames -of csv %t.mp4 | FileCheck %s --check-prefix=FRAMES
# RUN: not python %pyscript/play_ui.py %S/tic_tac_toe_ui.rl --show-clicks 2>&1 | FileCheck %s --check-prefix=ALONE
# RUN: not python %pyscript/play_ui.py %S/tic_tac_toe_ui.rl --video %t.no.mp4 --hotseat 2>&1 | FileCheck %s --check-prefix=HOTSEAT
# RUN: not ls %t.no.mp4
# REQUIRES: has_pygame, has_ffmpeg

# Two games written to videos, one with the clicks and one with chance.

# CHECK: stream,h264,yuv420p,10/1
# FRAMES: stream,25
# ALONE: --show-clicks is for a --video
# HOTSEAT: nobody is at the mouse in a --video
