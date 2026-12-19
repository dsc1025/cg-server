package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"math"
	"strconv"
	"strings"
)

func (c *gmCall) find(key string, facing, unique bool) (*link, string) {
	c.target = "character unresolved"
	if key == "" && !facing {
		return nil, "missing account"
	}
	var found *link
	for _, slot := range c.s.slots {
		p := c.s.links[slot]
		v := c.s.observer(p)
		if v == nil {
			continue
		}
		a := &v.login.State
		if facing {
			if key == "" || len(key) >= 32 || a.Name != key || cell(p) != frontCell(c.p, c.v) {
				continue
			}
		} else if key != string(p.owner.Account) || key != a.CDKey {
			continue
		}
		if found != nil && unique {
			return nil, "multiple online characters for account"
		}
		if found == nil || slot < found.entry.ID.Slot {
			found = p
		}
	}
	if found == nil {
		if facing {
			return nil, "named player not in front"
		}
		return nil, "account not online"
	}
	c.target = fmt.Sprintf("account=%s registration=%d serial=%d", found.owner.Account, found.owner.Registration, found.entry.ID.Serial)
	return found, ""
}

func (c *gmCall) locate() string {
	lookup := c.name == "usersearch" || c.name == "finduser"
	facing := c.name == "killplayer"
	if facing && c.args == "" {
		return c.fail("usage: [killplayer name]")
	}
	if !facing && strings.Contains(c.args, " ") {
		return c.fail("invalid account argument")
	}
	p, reason := c.find(c.args, facing, !lookup && !facing)
	if p == nil {
		return c.fail(reason)
	}
	if lookup {
		a := &c.s.observer(p).login.State
		return textPacket("Zd", fmt.Sprintf("account=%s name=%s group=%d floor=%d x=%d y=%d", a.CDKey, a.Name, a.MapID, a.Floor, a.X, a.Y))
	}
	if p == c.p {
		return c.fail("self disconnect rejected")
	}
	p.entry.Closing = true
	c.result = "disconnect requested"
	return textPacket("Zd", "GM disconnect requested.")
}

func (c *gmCall) announce() string {
	if c.args == "" || len(c.args) > 200 || strings.IndexFunc(c.args, func(r rune) bool { return r < 32 || r == 127 }) >= 0 {
		return c.fail("invalid announcement")
	}
	packet := []byte(textPacket("Zd", c.args))
	delivered, missed := 0, 0
	for _, slot := range c.s.slots {
		p := c.s.links[slot]
		if c.s.observer(p) == nil {
			continue
		}
		c.s.sendSelection(p, packet)
		if p.entry.Closing {
			missed++
		} else {
			delivered++
		}
	}
	c.target = fmt.Sprintf("online players queued=%d failed=%d", delivered, missed)
	if missed > 0 {
		c.result = "partial delivery"
		if delivered == 0 {
			c.result = "failed"
		}
	}
	return textPacket("Zd", fmt.Sprintf("Announcement queued for %d players. Failed: %d.", delivered, missed))
}

func (c *gmCall) warp() string {
	p := c.p
	args := c.args
	relative := c.name == "shortwarp"
	room := c.name == "roomwarp"
	group := room || strings.HasSuffix(c.name, "group")
	if c.name != "warp" && !relative && !room {
		key, rest, _ := strings.Cut(args, " ")
		facing := strings.HasPrefix(c.name, "warpplayer")
		var reason string
		p, reason = c.find(key, facing, !facing)
		if p == nil {
			return c.fail(reason)
		}
		args = strings.TrimLeft(rest, " ")
	}
	dest := game.Cell{}
	fields := []*int32{&dest.Map, &dest.Floor, &dest.X, &dest.Y}
	if room {
		var ok bool
		dest, ok = c.s.world.GMRoomDestination(&c.v.login.State, c.v.presence.Actor.Number())
		if !ok {
			return c.fail("invalid destination")
		}
		fields = nil
	}
	if relative {
		dest = cell(p)
		fields = fields[2:]
	}
	for _, field := range fields {
		token, rest, _ := strings.Cut(args, " ")
		n, err := strconv.ParseInt(token, 10, 32)
		n += int64(*field)
		if err != nil || n < math.MinInt32 || n > math.MaxInt32 {
			return c.fail("invalid destination")
		}
		*field = int32(n)
		args = strings.TrimLeft(rest, " ")
	}
	if args != "" {
		return c.fail("invalid destination")
	}
	c.target += fmt.Sprintf(" destination=%d/%d/%d/%d", dest.Map, dest.Floor, dest.X, dest.Y)
	to := point(dest)
	if relative {
		if !c.s.contains(dest) {
			return c.fail("destination outside map")
		}
	} else if !c.s.cfg.data.Walkable(to.Location, to.X, to.Y) {
		return c.fail("destination not walkable")
	}
	if group {
		ids := c.s.partyIDs(p, c.s.observer(p))
		for _, id := range ids {
			member := c.s.links[id.Slot]
			v := c.s.observer(member)
			if v == nil || member.entry.ID != id {
				return c.fail("party member offline")
			}
			if v.walk.busy || v.walk.battle {
				return c.fail("party member state prevents warp")
			}
		}
		for i, id := range ids {
			if !c.s.transferPlayers(c.s.links[id.Slot], to, c.q.now, false, nil) {
				c.result = "warp failed"
				if i > 0 {
					c.result = "party partially warped"
				}
				return textPacket("Zd", fmt.Sprintf("Warp stopped after %d of %d party members.", i, len(ids)))
			}
		}
		return textPacket("Zd", fmt.Sprintf("Warped %d party members.", len(ids)))
	}
	if cell(p) == dest {
		c.result = "already at destination"
		return textPacket("Zd", "Character is already at the destination.")
	}
	if !c.s.transferPlayers(p, to, c.q.now, false, nil) {
		return c.fail("warp failed")
	}
	return textPacket("Zd", "GM command completed.")
}
