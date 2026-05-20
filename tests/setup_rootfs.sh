#!/bin/bash
# Setup a busybox rootfs for testing
set -e

ROOTFS_DIR="${1:-tests/rootfs}"
BUSYBOX_URL="https://busybox.net/downloads/binaries/1.35.0-x86_64-linux-musl/busybox"

echo "=== Setting up Busybox rootfs at $ROOTFS_DIR ==="

# Create rootfs directory
mkdir -p "$ROOTFS_DIR/bin" "$ROOTFS_DIR/dev" "$ROOTFS_DIR/etc" \
         "$ROOTFS_DIR/home" "$ROOTFS_DIR/proc" "$ROOTFS_DIR/sys" \
         "$ROOTFS_DIR/tmp" "$ROOTFS_DIR/var" "$ROOTFS_DIR/root" \
         "$ROOTFS_DIR/mnt" "$ROOTFS_DIR/usr/bin" \
         "$ROOTFS_DIR/etc/init.d"

# Download busybox if not present
BUSYBOX_BIN="$ROOTFS_DIR/bin/busybox"
if [ ! -f "$BUSYBOX_BIN" ]; then
    echo "Downloading busybox..."
    if command -v wget &>/dev/null; then
        wget -q "$BUSYBOX_URL" -O "$BUSYBOX_BIN" || {
            echo "wget failed, trying to use system busybox"
            cp "$(which busybox)" "$BUSYBOX_BIN" 2>/dev/null || {
                echo "ERROR: Could not get busybox binary"
                echo "Install it: apt install busybox-static"
                exit 1
            }
        }
    elif command -v curl &>/dev/null; then
        curl -sL "$BUSYBOX_URL" -o "$BUSYBOX_BIN" || {
            cp "$(which busybox)" "$BUSYBOX_BIN" 2>/dev/null || {
                echo "ERROR: Could not get busybox binary"
                exit 1
            }
        }
    else
        cp "$(which busybox)" "$BUSYBOX_BIN" 2>/dev/null || {
            echo "ERROR: No busybox available. Install busybox-static"
            exit 1
        }
    fi
    chmod +x "$BUSYBOX_BIN"
fi

# Install busybox applets
echo "Installing busybox applets..."
"$BUSYBOX_BIN" --install "$ROOTFS_DIR/bin" 2>/dev/null || true

# Create essential device nodes (if not already present)
if [ ! -c "$ROOTFS_DIR/dev/null" ]; then
    # Try mknod; if it fails due to permissions, that's OK
    mknod "$ROOTFS_DIR/dev/null" c 1 3 2>/dev/null || true
    mknod "$ROOTFS_DIR/dev/zero" c 1 5 2>/dev/null || true
    mknod "$ROOTFS_DIR/dev/random" c 1 8 2>/dev/null || true
    mknod "$ROOTFS_DIR/dev/urandom" c 1 9 2>/dev/null || true
    mknod "$ROOTFS_DIR/dev/tty" c 5 0 2>/dev/null || true
    mknod "$ROOTFS_DIR/dev/console" c 5 1 2>/dev/null || true
fi

# Create /etc/passwd
if [ ! -f "$ROOTFS_DIR/etc/passwd" ]; then
    cat > "$ROOTFS_DIR/etc/passwd" << 'EOF'
root:x:0:0:root:/root:/bin/sh
nobody:x:65534:65534:nobody:/nonexistent:/bin/false
EOF
fi

# Create /etc/group
if [ ! -f "$ROOTFS_DIR/etc/group" ]; then
    cat > "$ROOTFS_DIR/etc/group" << 'EOF'
root:x:0:
nobody:x:65534:
EOF
fi

# Create /etc/hostname
echo "whale-container" > "$ROOTFS_DIR/etc/hostname"

# Create /etc/hosts
cat > "$ROOTFS_DIR/etc/hosts" << 'EOF'
127.0.0.1   localhost
::1         localhost
EOF

# Create /etc/fstab
touch "$ROOTFS_DIR/etc/fstab"

# Simple init script
cat > "$ROOTFS_DIR/etc/init.d/rcS" << 'EOF'
#!/bin/sh
mount -t proc none /proc
mount -t sysfs none /sys
mount -t tmpfs none /tmp
echo /sbin/mdev > /proc/sys/kernel/hotplug
mdev -s
EOF
chmod +x "$ROOTFS_DIR/etc/init.d/rcS"

echo "=== Rootfs ready at $ROOTFS_DIR ==="
echo "Size: $(du -sh "$ROOTFS_DIR" | cut -f1)"
