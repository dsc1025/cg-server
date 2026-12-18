package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/network"
	"net"
	"strconv"
)

func networkConfig(s config.Setup) (network.Config, error) {
	for _, k := range []string{"acserv", "gameservname", "acpasswd"} {
		if _, ok := s.Text[k]; !ok {
			return network.Config{}, fmt.Errorf("missing %s", k)
		}
	}
	for _, k := range []string{"acservport", "servernumber", "fdnum", "port"} {
		if _, ok := s.Numbers[k]; !ok {
			return network.Config{}, fmt.Errorf("missing %s", k)
		}
	}
	addr := func(host, key string) string {
		return net.JoinHostPort(host, strconv.Itoa(int(uint16(s.Numbers[key]))))
	}
	return network.Config{Address: addr("", "port"), Upstream: addr(s.Text["acserv"], "acservport"), Slots: int(s.Numbers["fdnum"]), NoDelay: s.Numbers["nodelay"] != 0, Reuse: s.Numbers["reuseaddr"] != 0}, nil
}
