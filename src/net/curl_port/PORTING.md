# TOUR v10 — libcurl integration preview

Built from the supplied TOUR-v10-source archive. Uses the existing upstream curl 8.24.0, lwIP 2.2.1 and Mbed TLS 3.6.8 source directories. No library downloads or replacements are needed. Original default build and existing ISOs are preserved.

## Install from src

    python3 /root/tour-v10/install.py
    make -j2 TOUR_SOCKETS=1 TOUR_CURL=1 kernel-curl.elf CC=i686-linux-gnu-gcc LD=i686-linux-gnu-ld AR=i686-linux-gnu-ar OBJCOPY=i686-linux-gnu-objcopy
    mkdir -p iso_curl/boot/grub
    cp kernel-curl.elf iso_curl/kernel.elf
    cp boot/grub/grub.cfg iso_curl/boot/grub/
    grub-mkrescue -d /tmp/grub-x86/usr/lib/grub/i386-pc -o tour-net-v10.iso iso_curl

## Tests inside TOUR

    sockettest
    netinfo
    ping google.com
    httpget https://example.com/
    httpstream https://www.google.com/
    webhook https://discord.com/api/webhooks/ID/TOKEN

Use a new webhook URL, keep it private and type a colon rather than a semicolon. Shell input is echoed. No application-level automatic retry of webhook POST. Success requires confirmed HTTP 200/204. Legacy HTTP commands remain accessible as legacyhttpget, legacyhttpstream, legacyhttppost, legacywebhook. httpget previews the first 16 KiB of the response body, httpstream consumes and counts the complete body without saving it. libcurl handles protocol framing.

## Verified here

- 407 C translation units compiled targeting i486; C objects partially linked. Existing assembly, linker and libgcc symbols remain for the real kernel link. No full boot tested.
- Host-side x86-64 tests use the same upstream curl, lwIP sockets, Mbed TLS and cooperative adapter with host-only fiber, entropy and time adaptations. Five socket loopback tests passed, including TCP, UDP, select and timeouts.
- Real libcurl loopback tests: redirect, 65536-byte body, chunked response, POST, truncated-response rejection.
- Real Mbed TLS loopback tests: verified TLS 1.3 and TLS 1.2 transfers; hostname mismatch and untrusted certificate rejection.
- Diagnostic C-only linker layout end 0x003d5d50, below 0x003ff000. Real kernel link has a guard to stop if the complete image overlaps the reserved page. Diagnostic ELF is not a bootable kernel.

## Limitations

Runtime QEMU testing, complete kernel linking, repeated public HTTPS requests, real Discord delivery, IPv6 external connectivity and physical NIC tests remain outstanding. Socket worker is cooperative and currently shell/kernel-only, not a fully independent kernel thread or user-space socket syscall ABI. No application-level socket isolation. Kernel protection remains a separate task. New curl build is HTTP/1.1 HTTP/HTTPS only; optional protocols, proxies, HTTP authentication, cookies and compression are not enabled. No HTTP/2 or HTTP/3. Existing features are retained in the legacy build. TLS certificate and hostname checks remain enabled; secure entropy is required. Preserve the working v8/v9 images.

## Licensing

New TOUR-specific integration is MIT. Existing source and third-party notices remain intact. curl uses its permissive curl licence; lwIP BSD-3-Clause; Mbed TLS may be used under Apache-2.0. No new GPL-only dependencies or copied U-Boot code in this update. Existing code and separately shipped GRUB/TinyCC have their own terms; this is not a whole-distribution licensing audit. No test keys or test CA are installed.
