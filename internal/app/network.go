package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/network"
	"net"
	"strconv"
)

func networkConfig(s config.Setup) (network.Config, error) {
	if s.Text["gameservname"] == "" {
		return network.Config{}, fmt.Errorf("missing gameservname")
	}
	for _, k := range []string{"servernumber", "fdnum", "port"} {
		if _, ok := s.Numbers[k]; !ok {
			return network.Config{}, fmt.Errorf("missing %s", k)
		}
	}
	addr := net.JoinHostPort("", strconv.Itoa(int(uint16(s.Numbers["port"]))))
	return network.Config{Address: addr, Slots: int(s.Numbers["fdnum"]), NoDelay: s.Numbers["nodelay"] != 0, Reuse: s.Numbers["reuseaddr"] != 0}, nil
}
