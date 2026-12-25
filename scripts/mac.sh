# How to compile our C++ for this Mac; sourced by the other scripts. Apple's
# tools can hold an incomplete copy of the C++ library that hides the whole one,
# so name the whole one.
cxx="c++ -std=c++20 -fno-exceptions -fno-rtti -nostdinc++ -isystem $(xcrun --show-sdk-path)/usr/include/c++/v1"
