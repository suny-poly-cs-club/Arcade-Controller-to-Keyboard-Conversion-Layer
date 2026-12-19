#include <fcntl.h>
#include <linux/uinput.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <signal.h>
#include <SDL3/SDL.h>

// Helper function to emit an input event
static void emit(int fd, int type, int code, int val) {
    struct input_event ie {};
    ie.type = type;
    ie.code = code;
    ie.value = val;
    write(fd, &ie, sizeof(ie));
}

static void pressKey(int device, int key) {
    emit(device, EV_KEY, key, 1); // Key press
    emit(device, EV_SYN, SYN_REPORT, 0);//tell the os to stop buffering the sent events
}

static void releaseKey(int device, int key) {
    emit(device, EV_KEY, key, 0); // Key press
    emit(device, EV_SYN, SYN_REPORT, 0);//tell the os to stop buffering the sent events
}

typedef enum {
    PROC_ALIVE,
    PROC_DEFUNCT, // Zombie (State 'Z')
    PROC_DEAD,    // Does not exist
    PROC_ERROR    // Permission denied or other error
} ProcessStatus;

static ProcessStatus checkProcessStatus(const pid_t pid) {
    //Check if the PID exists in the process table
    if (kill(pid, 0) == -1) {
        if (errno == ESRCH) {
            return PROC_DEAD;
        }
        if (errno == EPERM) {
            // Process exists, but we lack permission to signal it.
            // We can still try reading /proc/<pid>/stat below.
        } else {
            return PROC_ERROR;
        }
    }

    //Read /proc/<pid>/stat to see if it is defunct (Zombie)
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        // Process likely died right after kill() succeeded
        return (errno == ENOENT) ? PROC_DEAD : PROC_ERROR;
    }

    char buf[1024];
    if (!fgets(buf, sizeof(buf), fp)) {
        fclose(fp);
        return PROC_ERROR;
    }
    fclose(fp);

    // Format of /proc/<pid>/stat: "pid (comm) state ..."
    // Find the LAST ')' because the process name (comm) can contain spaces or parentheses
    char *rparen = strrchr(buf, ')');
    if (!rparen || *(rparen + 1) == '\0' || *(rparen + 2) == '\0') {
        return PROC_ERROR;
    }

    // The state character is right after ") "
    char state = *(rparen + 2);
    if (state == 'Z' || state == 'X') {
        return PROC_DEFUNCT;
    }

    return PROC_ALIVE;
}

int main(int argc, char *argv[]) {
    //Open the uinput device
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);//open in wright only non blocking mode
    if (fd < 0) {
        std::cerr << "Error opening /dev/uinput. Try running with sudo. "<<std::endl;
        perror("open");
        std::cerr << R"(Or add your user to the input group: `sudo usermod -aG input $USER` and create a udev rule in `/etc/udev/rules.d/99-uinput.rules` : `KERNEL=="uinput", MODE="0660", GROUP="input"`)"<<std::endl;
        std::cerr << R"(Then run the following command `echo "uinput" | sudo tee /etc/modules-load.d/uinput.conf` this will create a module-load config file so /dev/uinput is always available after a reboot: )" << std::endl;
        std::cerr << R"(Then run these commands to reload the Udev rules now `sudo modprobe uinput` `sudo udevadm control --reload-rules` `sudo udevadm trigger`)" << std::endl;
        std::cerr << "After that a reboot may still be required" << std::endl;
        return EXIT_FAILURE;
    }

    if (argc <2) {
        std::cerr << "Expected the command for a sub program but got nothing" << std::endl;
        close(fd);
        return EXIT_FAILURE;
    }

    //Enable key events and the specific key(s) you want to press
    ioctl(fd, UI_SET_EVBIT, EV_KEY);//tell the kernal what event types will be supported

    ioctl(fd, UI_SET_KEYBIT, KEY_W);
    ioctl(fd, UI_SET_KEYBIT, KEY_A);
    ioctl(fd, UI_SET_KEYBIT, KEY_S);
    ioctl(fd, UI_SET_KEYBIT, KEY_D);
    ioctl(fd, UI_SET_KEYBIT, KEY_SPACE);
    ioctl(fd, UI_SET_KEYBIT, KEY_J);
    ioctl(fd, UI_SET_KEYBIT, KEY_K);
    ioctl(fd, UI_SET_KEYBIT, KEY_L);

    //Configure the virtual device metadata
    struct uinput_setup usetup {};
    usetup.id.bustype = BUS_USB; //set the usb bus type
    usetup.id.vendor = 0x1234;  // Dummy vendor ID
    usetup.id.product = 0x5678; // Dummy product ID
    std::strcpy(usetup.name, "Virtual C++ Keyboard");

    ioctl(fd, UI_DEV_SETUP, &usetup);//device setup info
    ioctl(fd, UI_DEV_CREATE);//finalize setup and create the device


    //launch the target program
    int pid = fork();
    if (pid==0) {
        //sub process
        execvp(argv[1], &argv[1]);
        return EXIT_SUCCESS;
    }
    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    SDL_Init(SDL_INIT_JOYSTICK);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS ,"1");
    //Give the desktop environment a brief moment to recognize the new device
    sleep(1);

    bool quit = false;

    //UP DOWN LEFT RIGHT
    bool stickDirections[4] = {false,false,false,false};

    while (!quit) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    quit = true;
                    break;
                case SDL_EVENT_JOYSTICK_ADDED:
                    //open the controller, allowing it to be used
                    SDL_OpenJoystick(event.jdevice.which);
                    // std::cout << "Opened Joystick" << std::endl;
                    break;
                case SDL_EVENT_JOYSTICK_AXIS_MOTION:
                    if (event.jaxis.axis ==0) {// x-axis
                        if (event.jaxis.value <-1000) {
                            if (!stickDirections[2]) {
                                stickDirections[2] = true;
                                pressKey(fd, KEY_A);
                            }
                            if (stickDirections[3]) {
                                stickDirections[3] = false;
                                releaseKey(fd, KEY_D);
                            }
                        } else if (event.jaxis.value >1000) {
                            if (!stickDirections[3]) {
                                stickDirections[3] = true;
                                pressKey(fd, KEY_D);
                            }
                            if (stickDirections[2]) {
                                stickDirections[2] = false;
                                releaseKey(fd, KEY_A);
                            }
                        } else {
                            if (stickDirections[2]) {
                                stickDirections[2] = false;
                                releaseKey(fd, KEY_A);
                            }
                            if (stickDirections[3]) {
                                stickDirections[3] = false;
                                releaseKey(fd, KEY_D);
                            }
                        }
                    } else if (event.jaxis.axis ==1) {
                        if (event.jaxis.value < -1000) {
                            if (!stickDirections[0]) {
                                stickDirections[0] = true;
                                pressKey(fd, KEY_W);
                            }
                            if (stickDirections[1]) {
                                stickDirections[1] = false;
                                releaseKey(fd, KEY_S);
                            }
                        } else if (event.jaxis.value >1000) {
                            if (!stickDirections[1]) {
                                stickDirections[1] = true;
                                pressKey(fd, KEY_S);
                            }
                            if (stickDirections[0]) {
                                stickDirections[0] = false;
                                releaseKey(fd, KEY_W);
                            }
                        } else {
                            if (stickDirections[0]) {
                                stickDirections[0] = false;
                                releaseKey(fd, KEY_W);
                            }
                            if (stickDirections[1]) {
                                stickDirections[1] = false;
                                releaseKey(fd, KEY_S);
                            }
                        }
                    }
                    break;
                case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
                    switch (event.jbutton.button) {
                        case 0://A
                            pressKey(fd, KEY_SPACE);
                            break;
                        case 1://B
                            pressKey(fd, KEY_J);
                            break;
                        case 3://C
                            pressKey(fd, KEY_K);
                            break;
                        case 4://D
                            pressKey(fd, KEY_L);
                            break;
                        default: break;
                    }
                    break;
                case SDL_EVENT_JOYSTICK_BUTTON_UP:
                    switch (event.jbutton.button) {
                        case 0://A
                            releaseKey(fd, KEY_SPACE);
                            break;
                        case 1://B
                            releaseKey(fd, KEY_J);
                            break;
                        case 3://C
                            releaseKey(fd, KEY_K);
                            break;
                        case 4://D
                            releaseKey(fd, KEY_L);
                            break;
                        default: break;
                    }
                    break;

                default: break;
            }
        }

        SDL_Delay(2);
        //why is this how we check for an alive process
        if (checkProcessStatus(pid)!=PROC_ALIVE) {
            quit = true;
        }
    }
    // pressKey(fd, KEY_A);
    // releaseKey(fd, KEY_A);

    sleep(1);

    SDL_Quit();
    //Destroy the virtual device and close the file descriptor
    ioctl(fd, UI_DEV_DESTROY);//destroy the device
    close(fd);

    return EXIT_SUCCESS;
}
