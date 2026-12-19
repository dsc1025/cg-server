package app

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) switchFlag() string {
	s, a := c.s, &c.v.login.State
	enabled := strings.EqualFold(c.args, "on") || strings.EqualFold(c.args, "true") || c.args == "1"
	var bit int32
	label := "OFF"
	if enabled {
		bit, label = 1, "ON"
	}
	switch c.name {
	case "debug":
		a.OtherFlags = a.OtherFlags&^1 | bit
		c.target += fmt.Sprintf(" debug=%d", bit)
		return textPacket("Zd", "Debug "+label)
	case "macrocheck":
		s.policy.KickMacro = enabled
		c.target = fmt.Sprintf("macro_user_down=%d", bit)
		return textPacket("Zd", "Macro check "+label)
	case "fastnet":
		id := int32(621)
		if c.args == "" {
			id = 622
			if s.noCompress == 1 {
				label = "ON"
			}
		} else {
			s.noCompress = bit
		}
		c.target = fmt.Sprintf("nocompress=%d", s.noCompress)
		return textPacket("Zd", fmt.Sprintf(s.cfg.messages[id], label))
	case "battlemsg":
		before := a.DataFlags1 >> 1 & 1
		if strings.Contains(c.args, "off") {
			a.DataFlags1 &^= 2
		} else if strings.Contains(c.args, "on") {
			a.DataFlags1 |= 2
		}
		c.target += fmt.Sprintf(" battle_messages=%d->%d", before, a.DataFlags1>>1&1)
		if a.DataFlags1&2 != 0 {
			return textPacket("Zd", "Battle messages enabled.")
		}
		return textPacket("Zd", "Battle messages disabled.")
	}
	return c.invalid()
}

func (c *gmCall) macroConfig() string {
	const invalid = "MACRO CONFIG ERROR"
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.fail(invalid)
	}
	points, ok := gmNumber(args[0])
	matches, valid := gmNumber(args[1])
	if !ok || !valid || points < 10 || matches < 5 {
		return c.fail(invalid)
	}
	c.s.macroThresholds = [2]int32{points, matches}
	c.target = fmt.Sprintf("mouselist=%d mousecount=%d", points, matches)
	return textPacket("Zd", fmt.Sprintf("Macro point list: %d, match count: %d", points, matches))
}

func (s *server) battleRules() game.BattleRules {
	rules := game.ReadBattleRules(s.cfg.primary)
	if s.rescuePercent != nil {
		rules.RescuePercent = *s.rescuePercent
	}
	return rules
}

func (c *gmCall) rescue() string {
	arg, _, _ := strings.Cut(c.args, " ")
	if arg != "now" {
		digits := strings.TrimPrefix(arg, "+")
		end := 0
		for end < len(digits) && digits[end] >= '0' && digits[end] <= '9' {
			end++
		}
		n, _ := strconv.ParseUint(digits[:end], 10, 31)
		value := int32(n)
		c.s.rescuePercent = &value
	}
	percent := c.s.battleRules().RescuePercent
	c.target = fmt.Sprintf("rescue_percent=%d", percent)
	return textPacket("Zd", fmt.Sprintf("Rescue bonus: %d%%", percent))
}

func (c *gmCall) simpleLogout() string {
	status, _, selected := c.s.performLoginGate(c.q, c.p, c.v)
	if status != handled {
		c.result = "login gate unavailable or update failed"
	} else if !selected {
		c.result = "login gate rejected"
	} else {
		return c.s.mailNotice(616, "")
	}
	return c.s.mailNotice(617, "")
}
