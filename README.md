# Arcade Controller to Keyboard Conversion Layer
A thin layers that runs alongside your game to translate the arcade cabinet controls to normal keyboard inputs

# Key mapping

| Controll   | Key   |
|---|---|
| Joystick Up   | W  |
| Joystick Down  | S  |
| Joystick Left  | A  |
| Joystick Right  | D  |
| A  | SPACE  |
| B  | J  |
| C  | K  |
| D  | L  |

# Usage
Prefix your games launch command with `ackcl`

# Building
1. Clone this repo to your system
2. In the cloned directory run
```shell
cmake -B build -DCMAKE_BUILD_TYPE=Release
```
3. Then to build the binary run
```shell
cmake --build build -j 6
```
4. The binary should be located in the `build` folder

# Setup
To use this project, you will need to prepare your system.
1. Add your user to the input group
```shell
sudo usermod -aG input $USER
```
2. Create a udev rule in `/etc/udev/rules.d/99-uinput.rules` containing: `KERNEL=="uinput", MODE="0660", GROUP="input"`
3. Create a module-load config file so /dev/uinput is always available after a reboot by running the following commands
```shell
echo "uinput" | sudo tee /etc/modules-load.d/uinput.conf
sudo modprobe uinput
sudo udevadm control --reload-rules
sudo udevadm trigger
```
4. Reboot your system so these changes can properly take effect