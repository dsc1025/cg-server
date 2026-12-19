package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) ship() string {
	args := strings.Fields(c.args)
	down := c.name == "shipdown"
	count, usage := 2, "usage: ["+c.name+" ship-id harbor-id]"
	if down {
		count, usage = 1, "usage: [shipdown ship-id]"
	}
	if len(args) != count {
		return c.fail(usage)
	}
	id, ok := gmNumber(args[0])
	if !ok {
		return c.fail(usage)
	}
	var harbor int32
	if !down {
		harbor, ok = gmNumber(args[1])
		if !ok {
			return c.fail(usage)
		}
	}
	s := c.s
	ship := s.ships[id]
	if c.name == "shiptimer" {
		c.target = fmt.Sprintf("ship=%d harbor=%d", id, harbor)
		if !ship.Scheduled() {
			return c.fail("ship schedule unavailable")
		}
		seconds, found := ship.Arrival(c.q.now.Unix(), harbor)
		if !found {
			return c.fail("harbor not on route")
		}
		return textPacket("Zd", fmt.Sprintf("Ship %d to harbor %d: %d seconds.", id, harbor, seconds))
	}
	code := 1
	if vessel, found := s.cfg.data.Travel.Ships[id]; found && ship != nil {
		code = 2
		if ship.Docked() {
			code = 3
			target := vessel.Fields[1:5]
			valid := harbor == ship.Harbor
			if down {
				port, exists := s.cfg.data.Travel.Harbors[ship.Harbor]
				valid = exists
				target = port.Fields[1:5]
			}
			if valid {
				code = 5
				dest := game.Cell{Map: target[0], Floor: target[1], X: target[2], Y: target[3]}
				if s.warpParty(c.p, point(dest), c.q.now) {
					code = 0
				}
			}
		}
	}
	c.target += fmt.Sprintf(" ship=%d code=%d", id, code)
	if code != 0 {
		c.result = "ship transfer failed"
	}
	return textPacket("Zd", fmt.Sprintf("SHIP TAKE code = %d", code))
}
