package app

import (
	"fmt"
	"strings"
)

func (c *gmCall) useTech() string {
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.fail("invalid skill or technique index")
	}
	slot, ok := gmNumber(args[0])
	index, valid := gmNumber(args[1])
	if !ok || !valid {
		return c.fail("invalid skill or technique index")
	}
	c.target += fmt.Sprintf(" skill_slot=%d tech_slot=%d", slot, index)
	if c.s.cfg.data == nil || c.s.cfg.data.Skills == nil {
		return c.fail("skill execution or notification failed")
	}
	q := c.q
	if c.v.walk.battle {
		return c.fail("skill rejected")
	}
	q.fields = nil
	result, out, used := c.s.executeSkill(q, c.p, c.v, int(slot), int(index), 0)
	if result == failed {
		return string(out) + c.fail("skill execution or notification failed")
	}
	if !used {
		return string(out) + c.fail("skill rejected")
	}
	return string(out) + textPacket("Zd", "GM command completed.")
}

func (c *gmCall) putPet() string {
	n, valid := gmNumber(c.args)
	if !valid || n >= 5 {
		return c.fail("invalid pet slot")
	}
	slot := int(n)
	v := c.v
	pet := v.login.Pets[slot]
	if pet == nil {
		return c.fail("empty pet slot")
	}
	if c.s.world.HouseSaving(cell(c.p)) {
		return c.fail("house save pending")
	}
	for _, h := range v.presence.Pets {
		owned, ok := c.s.world.Pet(h)
		if !ok || owned.Owner != v.presence.Actor || owned.Bank || owned.Slot != slot || owned.Pet != pet {
			continue
		}
		c.target += fmt.Sprintf(" pet_slot=%d pet_number=%d", slot, h.Number())
		out := c.s.dropPet(c.p, v, slot, int32(c.q.now.Unix()))
		if v.login.Pets[slot] != nil {
			return out + c.fail("pet drop rejected")
		}
		if out == "" {
			return c.fail("pet dropped but refresh failed")
		}
		return out + textPacket("Zd", "GM command completed.")
	}
	return c.fail("empty pet slot")
}
