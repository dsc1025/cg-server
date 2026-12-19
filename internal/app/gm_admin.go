package app

import (
	"fmt"
	"strconv"

	"github.com/dsc1025/cg-server/internal/session"
)

func (c *gmCall) guildRent() string {
	amount, err := strconv.ParseInt(c.args, 10, 32)
	if err != nil {
		return c.fail("invalid rent amount")
	}
	id := c.v.login.State.GuildID
	g := c.s.guilds[id]
	if id < 0 || g == nil {
		return c.fail("guild not found")
	}
	c.target = fmt.Sprintf("guild=%d rent=%d->%d", id, g.Mark, amount)
	g.Mark = int32(amount)
	return textPacket("Zd", fmt.Sprintf(c.s.cfg.messages[1870], g.Mark))
}

func (c *gmCall) allLogout() string {
	s := c.s
	players, submitted := 0, 0
	for _, slot := range s.slots {
		p := s.links[slot]
		if p == c.p || s.observer(p) == nil {
			continue
		}
		players++
		if s.logout(p.entry.ID, p.owner) && p.entry.Phase() == session.Saving {
			submitted++
		}
	}
	c.target = fmt.Sprintf("logout_submitted=%d/%d", submitted, players)
	if submitted != players {
		c.result = "logout submission incomplete"
	}
	return textPacket("Zd", fmt.Sprintf("Logout submitted: %d/%d.", submitted, players))
}

func (c *gmCall) petLogFlag() string {
	switch c.args {
	case "on":
		c.s.petLogEnabled = true
		c.target = "pet_log_enabled=1"
	case "off":
		c.s.petLogEnabled = false
		c.target = "pet_log_enabled=0"
	default:
		return c.fail("invalid arguments")
	}
	return textPacket("Zd", "Pet mail logging "+c.args)
}
