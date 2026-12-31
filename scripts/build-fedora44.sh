#!/usr/bin/env bash
set -euo pipefail

sudo make deps
sudo make
sudo make install

exec gtk-launch org.geckgo.Browser
