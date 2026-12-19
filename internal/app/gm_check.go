package app

import (
	"bufio"
	"fmt"
	"os"

	"github.com/dsc1025/cg-server/internal/network"
)

func (c *gmCall) checkSystem() string {
	s := c.s
	if s.world == nil || s.world.Objects == nil {
		return c.fail("object pool unavailable")
	}
	path := s.cfg.setup.Resource("checksyslogfile")
	if path == "" {
		return c.fail("checksyslogfile unavailable")
	}
	f, err := os.Create(path)
	if err != nil {
		return c.fail("cannot open checksys log")
	}
	dst := bufio.NewWriter(f)
	count := s.world.CheckSystem(dst, s.goldLimit())
	seen := map[*network.Peer]int{}
	for _, slot := range s.slots {
		p := s.links[slot]
		v := s.observer(p)
		if v == nil || p.peer == nil {
			continue
		}
		number := v.presence.Actor.Number()
		if previous, ok := seen[p.peer]; ok {
			fmt.Fprintf(dst, "duplicate player connection: characters=%d,%d\n", previous, number)
			count++
		}
		seen[p.peer] = number
	}
	fmt.Fprintf(dst, "errors=%d\n", count)
	err = dst.Flush()
	if closeErr := f.Close(); err != nil || closeErr != nil {
		return c.fail("cannot write checksys log")
	}
	if count != 0 {
		c.result = "inconsistencies found"
	}
	return textPacket("Zd", fmt.Sprintf("checksys: %d errors. Details: %s", count, path))
}
