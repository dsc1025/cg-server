package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) toggleEncounter() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	a := &c.v.login.State
	a.OtherFlags ^= 8
	if a.OtherFlags&8 != 0 {
		c.target += " encounters=1->0"
		return textPacket("Zd", "Random encounters disabled.")
	}
	c.target += " encounters=0->1"
	return textPacket("Zd", "Random encounters enabled.")
}

func (c *gmCall) battleIn() string {
	v := c.v
	disabled := v.login.State.OtherFlags&8 != 0
	number, status := -1, -1
	if !disabled && !v.walk.follower {
		v.walk.commands = ""
		var h battleHandle
		h, status = c.s.createEncounter(c.p, game.EncounterRequest{}, c.q.now)
		if status == 0 {
			number = int(h.Number())
		}
	}
	c.target += fmt.Sprintf(" battle=%d status=%d", number, status)
	if number >= 0 {
		if !c.s.watchCompanion(v, v.battle, c.q.now) {
			return c.fail("battle started, companion watch failed")
		}
		return textPacket("Zd", "GM command completed.")
	}
	out := Numbers("dAgg", 0, 0)
	if disabled {
		return out + c.fail("encounters disabled")
	}
	c.result = "encounter unavailable"
	return out + textPacket("Zd", c.s.cfg.messages[1337])
}
