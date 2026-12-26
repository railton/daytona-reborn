//go:build unix

package main

import (
	"net"
	"syscall"
)

// readBuffer: the socket's receive buffer as the system set it (Linux tells
// twice what it took, its own bookkeeping included); 0: not known.
func readBuffer(c *net.UDPConn) int {
	rc, err := c.SyscallConn()
	if err != nil {
		return 0
	}
	n := 0
	rc.Control(func(fd uintptr) {
		n, _ = syscall.GetsockoptInt(int(fd), syscall.SOL_SOCKET, syscall.SO_RCVBUF)
	})
	return n
}
