[Nexo BO1](../README.md) / [Player guide](play.md) / Controllers

# Set up your controllers

[Guía en español](guia-1.4.1.md#elegir-mando-y-teclado) · [Layout screenshots](gallery.md#controllers) · [Earlier controller tests](validation-1.3.0.md#controllers)

## First connection

1. Install the complete package. Connect each controller by a supported USB data cable, wireless receiver or Bluetooth pairing. If Windows cannot see it, check the manufacturer's Windows driver or adapter first. Nexo loads its input libraries inside the game and leaves system drivers alone.
2. At the main menu, use the device for Player 1. Open the options menu, switch to **Controls** and select **Controller Layout** below **Gamepad**. Press a button on the pad you want to check. Look for the port number and model. Browsing the guide works with a keyboard even without a connected pad.
3. In **Controls**, open **Gamepad**. Check **Button Layout** and **Stick Layout**. Set sensitivity, inversion and vibration here.
4. Open **Split Screen**. Have each guest press the lower face button once on a separate pad. Confirm that only one seat joins. Use **Tab** or the left face button to cycle available local profiles. [Start a match](play.md#join-and-choose-profiles).

| Brand | Layouts in the guide | Select / Back | Notes |
| --- | --- | --- | --- |
| Xbox | 360, One, Series | A / B | Recognized One S, Elite, Elite 2 and Adaptive devices share the One diagram. |
| PlayStation | DualShock 3, DualShock 4, DualShock 4 V2, DualSense, DualSense Edge | Cross / Circle | A DS4 USB adapter may hide the hardware revision. Check the input driver if a DS3 is missing. |
| Nintendo | Switch Pro, Joy-Con pair, Switch 2 Pro, Joy-Con 2 pair, Wii U Pro, Wii U GamePad | B / A | Pair both Joy-Con halves before joining. A Wii U GamePad needs a compatible adapter that presents a game controller to Windows. |
| Steam | Steam Deck, Steam Controller, Steam Controller 2 | A / B | Steam Input can present a virtual controller. Check the selected layout if a trackpad acts as a mouse. |

## Change prompts for one port

**PAD** is the input port. **AUTO** follows detection. **PREVIEW** means you are browsing another diagram. **MANUAL** means a layout was saved for that port. Confirm the port before saving, particularly after swapping controllers.

| In Controller Layout | Keyboard | Controller |
| --- | --- | --- |
| Browse models | Left / Right | D-pad left / right |
| Change brands | Tab or Up / Down | Shoulder buttons or D-pad up / down |
| View extra controls on Nintendo and Steam pages | F2 | Left face button |
| Apply the displayed prompts to the active port | Enter or F3 | Left trigger |
| Return that port to automatic selection | F4 | Right trigger |
| Toggle motion aiming on the active layout if available | F5 | Press the right stick |
| Close the guide | Esc | Right face button |

A manual selection only changes prompts. Change the action bindings in **Gamepad**. After enabling motion aiming, close the guide and hold the left trigger in a match. Motion, rear controls, touchpads, vibration and lights depend on the reports the device and its driver provide. A diagram alone cannot confirm that those inputs are available.

[![Xbox 360 guide in Spanish with four controller brands and button assignments](media/v141/controller-layout.png)](gallery.md#controllers)

## If a controller looks wrong

- **Wrong model.** Restore **AUTO** with F4. If the port says Steam Input or shows a generic controller, try a direct connection or choose the matching page with F3. Translation software can hide the underlying hardware.
- **Two seats react to one controller.** Check for simultaneous physical and virtual devices. Use one input path, reconnect and rejoin from the lobby. If a driver is needed for the controller to work, keep it enabled.
- **A disconnected pad was replaced.** Reconnect before starting. Check the port again and reset a previous manual choice if needed. If the new device was assigned a different port, leave and rejoin the lobby.
- **Missing input library.** Close the game and use **Repair** in the installer. Keep the bundled 32-bit `NexoBO1\BO1-Pads\SDL3.dll` and `gamecontrollerdb.txt` together. If you use a custom SDL mapping, put it in `%LOCALAPPDATA%\BO1 Local\gamecontrollerdb.txt` and restart. To undo it, close the game and rename only the custom file.

## How detection works

The [game's input code](../engine/overlay/src/win32/bo1_devices.inl) loads SDL 3.4.22 and enables supported HID backends. On Windows it requests correlation between Raw Input and XInput. XInput remains a fallback. The [model table](../engine/overlay/src/win32/bo1_pad_models.h) uses device identifiers and checks physical type, mapped type, names and Steam Input information. It distinguishes a known virtual endpoint from an identified physical device where the driver supplies that distinction. Identical device reports can still lead to identical model names.

See SDL's [physical controller type](https://wiki.libsdl.org/SDL3/SDL_GetRealGamepadType), [Steam handle](https://wiki.libsdl.org/SDL3/SDL_GetGamepadSteamHandle) and [device ID definitions](https://github.com/libsdl-org/SDL/blob/main/src/joystick/usb_ids.h).
