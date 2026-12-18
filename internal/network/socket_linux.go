package network

import "syscall"

func setReuse(fd uintptr, enabled bool) error {
	v := 0
	if enabled {
		v = 1
	}
	return syscall.SetsockoptInt(int(fd), syscall.SOL_SOCKET, syscall.SO_REUSEADDR, v)
}
