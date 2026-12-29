FROM fedora:41

RUN dnf install -y --setopt=install_weak_deps=False \
        clang-tools-extra \
        cmake \
        dejavu-sans-fonts \
        ffmpeg-free \
        gcc-c++ \
        gh \
        git \
        mesa-dri-drivers \
        ninja-build \
        nodejs \
        npm \
        pipewire-libs \
        qt6-qtbase-devel \
        qt6-qtmultimedia-devel \
        qt6-qtwayland \
        sudo \
    && dnf clean all \
    && useradd --uid 1000 --create-home --shell /bin/bash deck \
    && usermod -aG wheel deck \
    && printf '%%wheel ALL=(ALL) NOPASSWD: ALL\n' > /etc/sudoers.d/wheel

USER deck
WORKDIR /home/deck
