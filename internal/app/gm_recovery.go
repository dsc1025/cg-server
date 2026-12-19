package app

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (c *gmCall) fieldLoyalty() string {
	c.target = "world pets"
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	if c.s.world == nil || c.s.world.Objects == nil {
		return c.fail("world objects unavailable")
	}
	n := c.s.world.Objects.RaiseFieldPetLoyalty()
	c.target += fmt.Sprintf(" changed=%d", n)
	return textPacket("Zd", fmt.Sprintf("Updated loyalty for %d field pets.", n))
}

func (c *gmCall) loyalty() string {
	const invalid = "invalid pet slot or loyalty"
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.fail(invalid)
	}
	slot, ok := gmNumber(args[0])
	n, err := strconv.ParseInt(args[1], 10, 32)
	if !ok || slot >= 5 || err != nil {
		return c.fail(invalid)
	}
	pet := c.v.login.Pets[int(slot)]
	if pet == nil {
		return c.fail("empty pet slot")
	}
	cfg := c.s.cfg
	if cfg.data == nil || cfg.data.Skills == nil || cfg.data.Crafting == nil {
		return c.fail("pet calculation unavailable")
	}
	if n > 10000 {
		n = 10000
	} else if n < -110000 {
		n = -10000
	}
	return c.edit(func(l *character.Login) (string, bool) {
		before := pet.Fields[51]
		pet.Fields[51] = int32(n)
		if l.RecalculatePet(int(slot), cfg.data, cfg.primary) != nil {
			return c.fail("pet recalculation failed"), false
		}
		c.target += fmt.Sprintf(" pet_slot=%d loyalty=%d->%d", slot, before, pet.Fields[51])
		return maskedNumbers("IsSy "+protocol.Number(slot), 0x8000, pet.Loyalty) + textPacket("Zd", fmt.Sprintf("Pet loyalty: %d.", pet.Fields[51])), true
	})
}

func (c *gmCall) recovery() string {
	n, err := strconv.ParseInt(c.args, 10, 32)
	a := &c.v.login.State
	if c.name == "sick" {
		if err != nil {
			return c.fail("invalid sickness level")
		}
		c.target += fmt.Sprintf(" sicklevel=%d->%d", a.SickLevel, n)
		a.SickLevel = int32(n)
		return textPacket("Zd", fmt.Sprintf("Sickness level: %d.", n))
	}
	heal := c.name == "heal"
	cfg := c.s.cfg
	missing := cfg.data == nil || cfg.data.Skills == nil || cfg.data.Crafting == nil
	if heal {
		if c.args != "" || missing {
			return c.fail("invalid arguments or recovery unavailable")
		}
	} else {
		if err != nil {
			return c.fail("invalid charm value")
		}
		if missing {
			return c.fail("character calculation unavailable")
		}
	}
	return c.edit(func(l *character.Login) (string, bool) {
		injury, charm := a.Injury, a.Charm
		if heal {
			a.Injury = 0
		} else {
			a.Charm = min(100, int32(n))
		}
		if l.RecalculateOwner(cfg.data, cfg.primary) != nil {
			return c.fail("character recalculation failed"), false
		}
		var out string
		if heal {
			a.HP, a.ForcePoint = l.Status.Values[0], l.Status.Values[1]
			out = maskedNumbers("aPc", 0xa, a.HP, a.ForcePoint) + maskedNumbers("UU", 0x1000, 0)
		} else {
			out = maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2])
		}
		healed, failed := 0, 0
		for i := 0; i < 5; i++ {
			pet := l.Pets[i]
			if pet == nil {
				continue
			}
			if l.RecalculatePet(i, cfg.data, cfg.primary) != nil {
				failed++
				continue
			}
			op := "IsSy " + protocol.Number(int32(i))
			if heal {
				pet.Fields[9], pet.Fields[10] = pet.Status.Values[0], pet.Status.Values[1]
				out += maskedNumbers(op, 0x28, pet.Fields[9], pet.Fields[10])
				healed++
			} else {
				out += maskedNumbers(op, 0x8000, pet.Loyalty)
			}
		}
		if heal {
			if failed != 0 {
				c.result = "pet recalculation failed"
			}
			c.target += fmt.Sprintf(" injury=%d->0 pets=%d failed=%d", injury, healed, failed)
			return out + textPacket("Zd", fmt.Sprintf("Healed character and %d pets. %s", healed, c.result)), true
		}
		c.target += fmt.Sprintf(" charm=%d->%d", charm, a.Charm)
		if failed != 0 {
			return out + c.fail("charm updated but status refresh incomplete"), true
		}
		return out + textPacket("Zd", fmt.Sprintf("Charm: %d.", a.Charm)), true
	})
}
