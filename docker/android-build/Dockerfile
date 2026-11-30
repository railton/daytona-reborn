# Builds the Android APK (platform/mobile/android) on Linux: JDK 17, the
# Android SDK's command-line tools, the platform, build tools, NDK and CMake
# the Gradle project asks for, Gradle itself and adb (platform-tools, to
# install on a phone over USB). Every version pinned. Built by
# scripts/docker-build-android.sh.
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        openjdk-17-jdk-headless python3 git ca-certificates curl unzip usbutils \
    && rm -rf /var/lib/apt/lists/*
ARG CMDLINE_TOOLS=commandlinetools-linux-15859902_latest.zip
ARG CMDLINE_TOOLS_SHA256=4e4c464f145a7512b57d088ac6c278c03c9eea610886b35a5e0804e74eedf583
ENV ANDROID_HOME=/opt/android-sdk
RUN curl -fsSL -o /tmp/clt.zip https://dl.google.com/android/repository/${CMDLINE_TOOLS} \
    && echo "${CMDLINE_TOOLS_SHA256}  /tmp/clt.zip" | sha256sum -c - \
    && mkdir -p ${ANDROID_HOME}/cmdline-tools && unzip -q /tmp/clt.zip -d ${ANDROID_HOME}/cmdline-tools \
    && mv ${ANDROID_HOME}/cmdline-tools/cmdline-tools ${ANDROID_HOME}/cmdline-tools/latest && rm /tmp/clt.zip
ENV PATH=${ANDROID_HOME}/cmdline-tools/latest/bin:${ANDROID_HOME}/platform-tools:$PATH
RUN yes | sdkmanager --licenses >/dev/null \
    && sdkmanager --install "platforms;android-36" "build-tools;36.0.0" "ndk;28.2.13676358" "cmake;3.31.6" "platform-tools" >/dev/null \
    && chmod -R a+rX ${ANDROID_HOME}
ARG GRADLE=gradle-9.1.0
ARG GRADLE_SHA256=a17ddd85a26b6a7f5ddb71ff8b05fc5104c0202c6e64782429790c933686c806
RUN curl -fsSL -o /tmp/gradle.zip https://services.gradle.org/distributions/${GRADLE}-bin.zip \
    && echo "${GRADLE_SHA256}  /tmp/gradle.zip" | sha256sum -c - \
    && unzip -q /tmp/gradle.zip -d /opt && mv /opt/${GRADLE} /opt/gradle && rm /tmp/gradle.zip
ENV PATH=/opt/gradle/bin:$PATH
RUN git config --system --add safe.directory '*'
WORKDIR /src
