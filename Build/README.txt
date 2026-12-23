Milkwave - Advanced MilkDrop2 Visualizer with Remote Control

MilkwaveVisualizer.exe: 
The Visualizer. You may run and use this independently without the Remote. The Microsoft D3DX9 helper is bundled beside the executable. The installer presents its terms; portable users must review and accept DirectX-Redistribution.txt on first launch. You can press F8 (or Right+Middle Mouse Button) anytime to start the Remote.

MilkwaveRemote.exe: 
The program to remotely control the Visualizer. When you start this, Visualizer will be started automatically if it's not already running.

settings.ini:
Settings for the Visualizer. Feel free to edit.

settings-remote.json:
Settings for the Remote. Feel free to edit.

tags-remote.json:
Use the Remote to tag your presets. You may also share this file with others, or delete the file to reset all existing tags.

script-default.txt:
An example script file that can be automatically run by the Remote line by line using the "Autoplay"-button, showcasing many of the possibilites regarding messaging and automation. You can edit this file to create your own scripts, or create new ones and load them by right-clicking the "From file"-label on the "Messages"-Tab.

audio-test.txt:
A simulated audio-band sequence used by the "Test" button on the Remote's Settings tab. Each data line is one step: hold-seconds, bass, mid and treble level (1.0 = track average). Lines starting with # are comments. The Visualizer also synthesises a matching waveform and FFT spectrum, so wave- and FFT-based presets react as well. The sequence repeats until you press "Stop" and is handy for checking a preset's audio reaction without playing music. It is also used by the preset conversion workflow.

sprites.ini:
Sprites definition file for the Visualizer. To display your own images, you must add a definition in this file and put the image in resources\sprites. You can trigger them by typing 00..99 in the Visualizer window when Sprite Mode is selected, or using the number buttons on the Remote.

messages.ini:
Messages definition file for the Visualizer. This is the standard MilkDrop way to display pre-defined messages. You can trigger them by typing 00..99 in the Visualizer window when Message Mode is selected. Using the Remote messaging features is more flexible and works in either mode, but this still works great eg. for assigning certain messages to fixed buttons.

precompile.txt:
A list of presets that will be precompiled (once) when you start the Visualizer. Feel free to edit.

For further information please visit the Milkwave page on GitHub: https://github.com/IkeC/Milkwave or click the "Help" link at the bottom of the Remote window.

If you need help, please check if your question or problem is already answered on GitHub: https://github.com/IkeC/Milkwave/issues. If not, feel free to open a new issue there. You may also contact me on https://bit.ly/Ikes-Discord if you like.

- IkeC