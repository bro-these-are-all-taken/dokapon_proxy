# dokapon proxy

A simple proof of concept for DLL injection/proxying for Dokapon Kingdom Connect (PC).

A lot of this code uses stripped down (Windows only) functions I wrote for a core 
game library in C. In future revisions, I plan on dropping a lot of this due to the 
unneeded complexity of managing state that a game engine needs. I'll probably also 
look at switching to another language like C++/Zig/Odin.

### Testing

If you wanna test it out for whatever reason, I've left a DLL (`glew32.dll`) in the **Releases** section.

1. Rename the `glew32.dll` file in the game's executable directory to `original_glew32.dll`.
2. Download the `glew32.dll` file from Releases or build the `dokapon_proxy` target in CMake, 
and rename the compiled DLL to `glew32.dll`.
3. Place `glew32.dll` inside the game's executable directory and either run the game through 
File Explorer or Steam.

You'll know you've succeeded if the game generates a `loader_log.txt` file in the game's 
executable directory and the game displays the dear imgui widgets.

### Building

I haven't put too much thought into making this buildable since this is a proof of concept,
but if you do plan on building it you'll need a copy of CMake and either MSVC or Clang.
I've been building this myself using `clang-cl`.

Running the scripts inside `/scripts/` is not necessary for building, I have already
generated a `.def` file needed for DLL proxying at `/sources/proxy.def`.
