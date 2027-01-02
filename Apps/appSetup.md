Prepare your Flipper

Before developing:

Connect the Flipper Zero to Ubuntu with a data-capable USB cable.
Open qFlipper.
Install the latest official firmware.
Make sure a microSD card is installed.
Close qFlipper before using ufbt launch, because both programs may try to access the same USB connection.

```
sudo apt update

sudo apt install -y \
    python3 \
    python3-pip \
    python3-venv \
    pipx \
    git \
    build-essential
```
Verify Pipx is installed
```
pipx ensurepath
```

Reload Bash
```
source ~/.bashrc
```

# Install ufbt
```
pipx install ufbt
```

## Make a Dir
```
mkdir app
cd app
```

### Install App
```
ufbt create APPID=basic_app
```


## Build 
```
    ufbt clean
    ufbt
```


