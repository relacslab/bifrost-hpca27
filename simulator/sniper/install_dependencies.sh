#!/bin/bash
# Install the packages needed to build Sniper and to run the analysis scripts
# (tested on Ubuntu 20.04). Requires sudo.

# Exit immediately if a command exits with a non-zero status
set -e

echo "Installing packages"
sudo apt-get update
sudo apt-get install -y build-essential g++ g++-10 make zlib1g-dev libbz2-dev libsqlite3-dev libboost-dev wget \
    python3 python3-pip python3-dev

# Python packages for the CSV files and figures
# (Ubuntu 23.04+ blocks pip on the system Python (PEP 668); the distribution packages are used instead)
python3 -m pip install --user pandas numpy matplotlib \
    || sudo apt-get install -y python3-pandas python3-numpy python3-matplotlib

echo "Package installation completed"
