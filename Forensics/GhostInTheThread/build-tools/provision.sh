#!/bin/sh
set -eu

payload=/tmp/sunchan-build
test "$(id -u)" -eq 0
test -f /etc/alpine-release
cat > /etc/apk/repositories <<'EOF'
https://dl-cdn.alpinelinux.org/alpine/v3.24/main
https://dl-cdn.alpinelinux.org/alpine/v3.24/community
EOF
# The release is pinned; save resolved package versions in the host build log.
apk add --no-cache $(cat "$payload/build-tools/packages.txt")

if ! id hiro >/dev/null 2>&1; then
    adduser -D -s /bin/bash hiro
fi
addgroup hiro wheel
mkdir -p /srv/sunchan/www /srv/sunchan/uploads /var/lib/sunchan
cp -a "$payload/src/www/." /srv/sunchan/www/
cp -a "$payload/rootfs-overlay/." /
sed -i '/^hiro:/s@:[^:]*$@:/bin/bash@' /etc/passwd
cat > /home/hiro/.bashrc <<'EOF'
alias ls="eza -la --color=auto --group-directories-first"
EOF
cat > /home/hiro/.bash_profile <<'EOF'
if [ -f "$HOME/.bashrc" ]; then
    . "$HOME/.bashrc"
fi
EOF
chown -R hiro:hiro /home/hiro
chown -R root:root /var/lib/sunchan
find /var/lib/sunchan -type d -exec chmod 0555 {} +
find /var/lib/sunchan -type f -exec chmod 0444 {} +
chown -R nginx:nginx /srv/sunchan/uploads

mkdir -p /etc/doas.d
printf 'permit nopass hiro as root\n' > /etc/doas.d/hiro.conf
chmod 600 /etc/doas.d/hiro.conf
mkdir -p /usr/local/sbin
cat > /usr/local/sbin/hiro-login <<'EOF'
#!/bin/sh
exec /bin/login -f hiro
EOF
chmod 755 /usr/local/sbin/hiro-login
sed -i '/^[^#].*:.*getty/d' /etc/inittab
cat >> /etc/inittab <<'EOF'
tty1::respawn:/sbin/getty -n -l /usr/local/sbin/hiro-login 38400 tty1
ttyS0::respawn:/sbin/getty -n -l /usr/local/sbin/hiro-login 115200 ttyS0 vt100
EOF
printf 'sunchan\n' > /etc/hostname
hostname sunchan
cat > /etc/network/interfaces <<'EOF'
auto lo
iface lo inet loopback

auto eth0
iface eth0 inet dhcp
EOF
if [ -f /etc/default/grub ]; then
    cat >> /etc/default/grub <<'EOF'
GRUB_CMDLINE_LINUX="$GRUB_CMDLINE_LINUX net.ifnames=0 console=tty0 console=ttyS0,115200"
EOF
    grub-mkconfig -o /boot/grub/grub.cfg
fi
if [ -f /etc/update-extlinux.conf ]; then
    printf '\ndefault_kernel_opts="quiet net.ifnames=0 console=tty0 console=ttyS0,115200"\n' >> /etc/update-extlinux.conf
    update-extlinux
fi
# Include the disk-controller drivers needed by QEMU and a basic OVA import.
printf 'features="ata base ext4 scsi virtio"\n' > /etc/mkinitfs/mkinitfs.conf
for kernel_dir in /lib/modules/*; do
    mkinitfs "${kernel_dir##*/}"
done

rm -f /etc/nginx/http.d/default.conf
cp "$payload/build-tools/nginx.conf" /etc/nginx/http.d/sunchan.conf
sed -i 's/^user = .*/user = nginx/; s/^group = .*/group = nginx/' /etc/php84/php-fpm.d/www.conf
sed -i 's@^listen = .*@listen = 127.0.0.1:9000@' /etc/php84/php-fpm.d/www.conf
mkdir -p /var/log/nginx /run/nginx
rc-update add networking boot
rc-update add php-fpm84 default
rc-update add nginx default
nginx -t
php-fpm84 -t

# Cloud bootstrap and remote login are unnecessary in the delivered appliance.
for service in cloud-init-local cloud-init cloud-config cloud-final cloud-init-ds-identify cloud-init-hotplugd sshd chronyd; do
    rc-update del "$service" 2>/dev/null || true
done
touch /etc/cloud/cloud-init.disabled
rm -rf /var/lib/cloud /etc/ssh/ssh_host_* /home/alpine/.ssh
if id alpine >/dev/null 2>&1; then deluser alpine; fi
rm -rf /home/alpine
remove_packages=
for package in cloud-init cloud-init-openrc cloud-init-pyc cloud-init-udev cloud-utils-growpart openssh openssh-server openssh-server-common; do
    if apk info -e "$package" >/dev/null 2>&1; then
        remove_packages="$remove_packages $package"
    fi
done
if [ -n "$remove_packages" ]; then apk del $remove_packages; fi
echo SUNCHAN_PACKAGES_BEGIN
apk info -v | sort
echo SUNCHAN_PACKAGES_END
sync
