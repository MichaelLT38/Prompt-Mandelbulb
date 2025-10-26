# mandelAI

Simple Mandelbulb ray-marching renderer (SDL2 + GLEW + OpenGL).

Build:
  sudo apt install build-essential pkg-config libsdl2-dev libglew-dev libgl1-mesa-dev
  gcc mandelbulb.c -o mandelbulb $(pkg-config --cflags --libs sdl2) -lGLEW -lGL -lm

Run:
  ./mandelbulb