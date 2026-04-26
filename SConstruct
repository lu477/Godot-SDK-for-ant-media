#!/usr/bin/env python
import os
import sys

env = SConscript("godot-cpp/SConstruct")

# Add our source files
env.Append(CPPPATH=["src/"])
sources = Glob("src/*.cpp")

# Link FFmpeg libraries (replacing libvpx)
env.Append(LIBS=["avcodec", "avformat", "avutil", "swscale"])

# Set library name based on platform
if env["platform"] == "macos":
    library = env.SharedLibrary(
        "bin/libgodot_antmedia.{}.{}.framework/libgodot_antmedia.{}.{}".format(
            env["platform"], env["target"], env["platform"], env["target"]
        ),
        source=sources,
    )
elif env["platform"] == "windows":
    library = env.SharedLibrary(
        "bin/libgodot_antmedia.{}.{}.{}{}".format(
            env["platform"], env["target"], env["arch"], env["SHLIBSUFFIX"]
        ),
        source=sources,
    )
else:
    library = env.SharedLibrary(
        "bin/libgodot_antmedia.{}.{}.{}{}".format(
            env["platform"], env["target"], env["arch"], env["SHLIBSUFFIX"]
        ),
        source=sources,
    )

Default(library)
