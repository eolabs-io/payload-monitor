# How to compile our C++ for this computer; sourced by the other scripts. The
# coverage in test.sh needs Clang, and LLVM's tools from the same version.
options="-std=c++20 -fno-exceptions -fno-rtti"
# Like the board's build, allow {.name = value} to leave some names out.
warnings="-Wall -Wextra -Werror -Wno-missing-field-initializers"
if [ "$(uname)" = Darwin ]; then
    # Apple's tools can hold an incomplete copy of the C++ library that hides
    # the whole one, so name the whole one.
    cxx="c++ $options -nostdinc++ -isystem $(xcrun --show-sdk-path)/usr/include/c++/v1"
    llvm="xcrun "
else
    cxx="clang++ $options"
    llvm=
fi
