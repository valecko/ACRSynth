# ACRSynth for Windows: build image = mt32pi-build + MinGW-w64 (GCC for Windows, x86_64)
#   docker build -t mt32pi-win D:\Sources\CPP\ACRSynth\docker\win
FROM mt32pi-build
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++-mingw-w64-x86-64 \
 && update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix \
 && update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix \
 && rm -rf /var/lib/apt/lists/*
