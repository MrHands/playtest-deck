FROM fedora:41

ARG KDE_SDK_VERSION=6.8

RUN dnf install -y --setopt=install_weak_deps=False \
        clang-tools-extra \
        cmake \
        dejavu-sans-fonts \
        ffmpeg-free \
        flatpak \
        flatpak-builder \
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
    && dnf clean all

RUN flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo

RUN flatpak install -y --noninteractive flathub \
        "org.kde.Platform//${KDE_SDK_VERSION}" \
        "org.kde.Sdk//${KDE_SDK_VERSION}"

RUN flatpak list --runtime --columns=application,branch | grep -q 'org.kde.Sdk'

RUN useradd --uid 1000 --create-home --shell /bin/bash deck \
    && usermod -aG wheel deck \
    && printf '%%wheel ALL=(ALL) NOPASSWD: ALL\n' > /etc/sudoers.d/wheel

USER deck
WORKDIR /home/deck
