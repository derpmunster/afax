#!/bin/bash
# What the Linux jobs need to build and test ÄfÄX.
set -e
sudo apt-get update
sudo apt-get install -y ninja-build xvfb libasound2-dev libx11-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype-dev \
  libfontconfig1-dev libgl1-mesa-dev gdb python3-markdown fonts-dejavu-core
