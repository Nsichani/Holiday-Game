# Four-theme demo

For first boot and packing up, see the [lab checklist](LAB_CHECKLIST.md).

From the Ubuntu VM, with the board connected over SSH:

```sh
python3 tools/play_survival.py cpu
python3 tools/play_survival.py fpga
```

The launcher uses the board installation at `/home/root/eneb454-themes`. FPGA mode needs the already verified accelerator image and scanout setup described in the [deployment guide](../presentation_assets/DEPLOYMENT.md). To deploy a fresh test copy, run `hardware/tools/stage_userspace.sh`, then pass the printed directory with `--directory` to either launch command.

Use Left and Right to cycle through Halloween, Christmas, Space, and Dr. Wu. Press Enter to play or X or Esc to exit. During play, WASD and QEZC move and aim, F attacks, and X or Esc exits. R retries after game over. For direct launch and benchmark compatibility, the board binary still accepts an optional theme argument: `halloween`, `christmas`, `space`, or `dr-wu`.

| Theme | Attack | Preview |
|---|---|---|
| Halloween | Glowing pumpkins | Crescent moon and cemetery |
| Christmas | Presents from Santa’s gift sack | Snow and fir trees |
| Space | Laser pulses | Stars and a ringed planet |
| Dr. Wu | DE10-Nano-style FPGA boards | Engineering lab with benches, boards, and a classroom screen |

Dr. Wu’s pixel sprite follows the supplied classroom photo. It uses the olive-gray blazer, dark shirt, short hair, and glasses. Classroom quips alternate every three kills and expire after a brief display. Santa also has occasional dialogue.

The Ubuntu VM desktop has **Holiday Survival (CPU)** and **Holiday Survival (FPGA)** launchers. Open either one, then keep the terminal focused while playing on the DE10-Nano’s HDMI monitor.

## Capture

Keep the game running while capturing. Open a second VM terminal in the repository and run one of these commands:

```sh
python3 tools/capture_survival.py fpga screenshot.png
python3 tools/capture_survival.py fpga demo.gif --frames 48
```

Use `cpu` instead when capturing CPU mode. The capture tool uses Pillow and reads the game viewport from the board over SSH. It captures a silent GIF with approximate frame timing based on the SSH samples. To record HDMI and music together, capture the monitor and the VM’s audio output.

## Audio

The launcher plays one bundled WAV loop per theme through the VM. Halloween uses a dark organ melody. Christmas has a bell arrangement of the “Jingle Bells” refrain. Space uses echoing synth arpeggios. Dr. Wu has an original, playful classroom piano-style tune. To change notes or instruments, edit the score in `tools/theme_music.py` and regenerate the WAV files:

```sh
python3 tools/theme_music.py assets/audio
```

For an alternate Dr. Wu track, pass `--lab-audio PATH` with a lab ZIP or mono PCM WAV. The current soundtrack is the default even when the lab ZIP is in Downloads.

The lab’s audio examples target a different FPGA audio core. This board image plays music through the VM, so direct SSH launches are silent. Use `--mute` for silent testing. A missing VM audio player also leaves the game playable in silence.

The existing performance files describe the checkpointed three-theme renderer. They remain historical measurements of that version.

## Board validation

On the physical DE10-Nano, both backends passed menu navigation for all four themes, Enter to start, keyboard movement and attacks, and X and Esc exit. The FPGA used the verified buffered scanout image. The VM plays the theme audio separately from the board’s HDMI image. [Board screenshots and clips](../assets/demo/)
