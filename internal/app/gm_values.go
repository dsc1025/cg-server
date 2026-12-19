package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strconv"
)

func (c *gmCall) updateDP() string {
	const invalid = "invalid arguments or duel update unavailable"
	u := c.s.upstream
	a := &c.v.login.State
	if c.args != "" || u == nil || !u.ready || len(a.Name) >= 32 || len(a.CDKey) >= 32 {
		return c.fail(invalid)
	}
	up := c.s.links[u.id.Slot]
	if up == nil || up.entry == nil || up.entry.ID != u.id || !up.entry.Upstream || up.entry.Closing {
		return c.fail(invalid)
	}
	record := protocol.Escape(prepared(fmt.Sprintf("%d|%s", a.Level, a.Name), 95))
	packet := Numbers("DBUpdateEntryInt db_duel "+databaseKey(a.CDKey, a.Registration)+" "+protocol.Number(max(0, a.DuelPoint))+" "+record,
		c.p.entry.ID.Serial, int32(c.v.presence.Object.Number()))
	if len(packet) >= 384 || !up.peer.Queue([]byte(packet)) {
		return c.fail("duel update queue failed")
	}
	c.result = "queued"
	return textPacket("Zd", fmt.Sprintf("Duel update queued for %d points.", a.DuelPoint))
}

func (c *gmCall) edit(apply func(*character.Login) (string, bool)) string {
	var out string
	if !c.s.world.EditAssets(c.v.presence, &c.v.login, func(l *character.Login) bool {
		var ok bool
		out, ok = apply(l)
		if !ok {
			return false
		}
		preview := c.p.stream
		_, err := preview.Encode([]byte(out), c.s.dict, false)
		return err == nil
	}) {
		if c.result == "ok" {
			return c.fail("refresh unavailable")
		}
		return out
	}
	return out
}

func (c *gmCall) value() string {
	n, ok := gmNumber(c.args)
	if c.name == "gold" || c.name == "hp" || c.name == "fp" || c.name == "dp" {
		value, err := strconv.ParseInt(c.args, 10, 32)
		n, ok = int32(value), err == nil
		if c.name != "dp" {
			n = max(0, n)
		}
	}
	maximum := max(1, c.s.cfg.primary.Integer("maxlevel", 130))
	invalid := "invalid amount or character state"
	if c.name == "lvup" {
		invalid = "invalid points or character state"
	} else if c.name == "dp" {
		invalid = "invalid duel score or character state"
	}
	if !ok || c.name == "level" && (n < 1 || n > maximum) || c.name == "setpenalty" && n > 5 || c.name == "setinjury" && n > 100 {
		return c.fail(invalid)
	}
	if c.name == "gold" {
		limit := max(1, c.s.cfg.primary.Integer("maxgoldhave", 1)) * 10000
		if limit < 0 {
			return c.fail(invalid)
		}
		n = min(limit, n)
	}
	return c.edit(func(l *character.Login) (string, bool) {
		a, v := &l.State, &l.Status
		var field *int32
		var mask int32
		name := c.name
		switch name {
		case "level":
			field, mask = &a.Level, 0x8000
		case "exp":
			field, mask = &a.Exp, 0x2000
		case "lvup":
			field, name = &a.LevelUpPoint, "Level-up points"
		case "dp":
			field = &a.DuelPoint
		case "gold":
			field, mask, name = &a.Gold, 0x8000000, "Gold"
		case "hp":
			field, mask = &a.HP, 2
		case "fp":
			field, mask = &a.ForcePoint, 8
		case "vital":
			field, mask = &a.Vital, 0xf0024
		case "str":
			field, mask = &a.Str, 0xf0044
		case "tgh":
			field, mask = &a.Tough, 0xf0084
		case "quick", "setinjury":
			field, mask = &a.Quick, 0xf0104
			if name == "setinjury" {
				field = &a.Injury
			}
		case "magic":
			field, mask = &a.Magic, 0xf0214
		case "stamina":
			field, mask = &a.Power, 0x400
		case "dex":
			field, mask = &a.Dex, 0x800
		case "int":
			field, mask = &a.Intelligence, 0x1000
		case "setpenalty":
			field = &a.Penalty
		default:
			return c.invalid(), false
		}
		before := *field
		*field = n
		var packet string
		switch c.name {
		case "level", "exp":
			packet = maskedNumbers("aPc", mask, n)
		case "lvup":
			packet = Numbers("kg", n)
		case "dp":
			packet = maskedNumbers("UU", 0x800, n)
		default:
			if l.Recalculate(c.s.cfg.data, c.s.cfg.primary) != nil {
				return c.fail(invalid), false
			}
			if c.name == "setpenalty" {
				status, err := characterSummary(l, c.s.cfg.data, int(maximum), false)
				if err != nil {
					return c.fail(invalid), false
				}
				packet = maskedNumbers("UU", 0x4000, a.Penalty) + status
			} else {
				values := [...]int32{0, a.HP, v.Values[0], a.ForcePoint, v.Values[1], v.Attributes[0] / 100,
					v.Attributes[1] / 100, v.Attributes[2] / 100, v.Attributes[3] / 100, v.Attributes[4] / 100,
					v.Modifiers[13], v.Modifiers[14], v.Modifiers[15], 16: v.Values[2], v.Values[3], v.Values[4], v.Values[5], 27: a.Gold}
				var selected []int32
				for i, value := range values {
					if mask&(1<<i) != 0 {
						selected = append(selected, value)
					}
				}
				packet = maskedNumbers("aPc", mask, selected...)
			}
		}
		c.target += fmt.Sprintf(" %s=%d->%d", c.name, before, *field)
		reply := fmt.Sprintf("%s set to %d.", name, *field)
		if c.name == "setinjury" {
			packet += maskedNumbers("UU", 0x1000, a.Injury)
			reply = fmt.Sprintf("Injury %d (class %d). ok", a.Injury, (a.Injury+24)/25)
		} else if c.name == "dp" {
			reply = fmt.Sprintf("Duel points set to %d. ok", n)
		}
		return packet + textPacket("Zd", reply), true
	})
}
