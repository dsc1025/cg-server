package app

import "fmt"

func (c *gmCall) party() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	done := textPacket("Zd", "GM command completed.")
	if c.name == "joinparty" {
		status, out := c.s.requestPartyJoin(c.p, c.v)
		if status != handled {
			return c.fail("party request failed")
		}
		return string(out) + done
	}
	role := 0
	incomplete := false
	if c.v.walk.follower {
		role = 2
		incomplete = c.s.partyIDs(c.p, c.v)[0] == c.p.entry.ID
	} else if guildParty(c.v) {
		role = 1
	}
	out := c.s.leaveParty(c.p, c.v)
	c.target += fmt.Sprintf(" party_role=%d->0", role)
	if incomplete {
		return out + c.fail("party leave incomplete")
	}
	return out + done
}
