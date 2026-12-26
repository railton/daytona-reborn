//go:build !unix

package main

import "net"

// readBuffer: not asked on this system.
func readBuffer(*net.UDPConn) int { return 0 }
