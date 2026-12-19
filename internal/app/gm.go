package app

import (
	"fmt"
	"strconv"
	"strings"
)

const gmUnknown = "Unknown GM command or invalid arguments."

type gmCall struct {
	menu   []gmEntry
	s      *server
	p      *link
	v      *player
	q      request
	name   string
	args   string
	target string
	result string
}

func (c *gmCall) fail(reason string) string {
	c.result = reason
	return textPacket("Zd", "GM command failed: "+reason+".")
}

func (c *gmCall) invalid() string {
	c.result = "invalid arguments"
	return textPacket("Zd", gmUnknown)
}

func (s *server) gmCommand(p *link, v *player, q request, command string) (string, bool) {
	name, args, _ := strings.Cut(command, " ")
	account := string(p.owner.Account)
	allowed := s.accountActor(p.entry, true) == p
	entry, known := gmLookup(name)
	if !known && !allowed {
		return "", false
	}
	c := gmCall{s: s, p: p, v: v, q: q, name: name, args: strings.Trim(args, " "), target: fmt.Sprintf("character=%d", v.presence.Actor.Number()), result: "ok"}
	var out string
	switch {
	case !allowed:
		c.result = "denied"
		out = textPacket("Zd", "GM command denied.")
	case !known || entry.run == nil:
		if !known {
			name = "<unknown>"
		}
		out = c.invalid()
	default:
		c.menu = gmCommands
		out = entry.run(&c)
	}
	s.cfg.events.print("[GM] time=%d account=%q registration=%d serial=%d command=%s target=%q result=%q", q.now.Unix(), account, p.owner.Registration, p.entry.ID.Serial, name, c.target, c.result)
	return out, true
}

func (c *gmCall) help() string {
	var out strings.Builder
	line := "GM commands:"
	for _, cmd := range c.menu {
		if cmd.run == nil {
			continue
		}
		if c.args != "" {
			if c.args == cmd.name {
				return textPacket("Zd", cmd.usage)
			}
			continue
		}
		if len(line)+1+len(cmd.name) >= 384 {
			out.WriteString(textPacket("Zd", line))
			line = ""
		}
		if line != "" {
			line += " "
		}
		line += cmd.name
	}
	if c.args != "" {
		return c.invalid()
	}
	return out.String() + textPacket("Zd", line)
}

func (c *gmCall) sysinfo() string {
	if c.args != "" {
		return c.invalid()
	}
	connected, online := 0, 0
	for _, p := range c.s.links {
		if p.entry == nil || p.entry.Upstream {
			continue
		}
		connected++
		if c.s.observer(p) != nil {
			online++
		}
	}
	u := c.s.world.Usage()
	msg := fmt.Sprintf("Online characters: %d. Client connections: %d. Map objects: %d/%d. Player slots: %d/%d. Item slots: %d/%d.",
		online, connected, u.Objects.Used, u.Objects.Capacity, u.Players.Used, u.Players.Capacity, u.Items.Used, u.Items.Capacity)
	if u.Pets.Capacity > 0 {
		msg += fmt.Sprintf(" Pet slots: %d/%d.", u.Pets.Used, u.Pets.Capacity)
	}
	if u.NPCs.Capacity > 0 {
		msg += fmt.Sprintf(" NPC slots: %d/%d.", u.NPCs.Used, u.NPCs.Capacity)
	}
	return textPacket("Zd", msg)
}

func gmChat(msg string, color int32) string {
	return chatPacket(-1, "P|"+prepared(msg, 2045), color, 0)
}

func (c *gmCall) query() string {
	if c.name == "checkfame" || c.name == "nullpo" {
		return ""
	}
	if c.args != "" {
		return c.invalid()
	}
	a := &c.v.login.State
	switch c.name {
	case "showVersion":
		return gmChat("Ver.P3_008.1 (2005/03/31)", 0)
	case "trialflg":
		return textPacket("Zd", fmt.Sprintf("TrialFlg = %d", c.v.trial))
	case "checkdpnum":
		return gmChat(fmt.Sprintf("DataPlaceNumber = %d", a.DataPlaceNumber), 4)
	case "checkrecipe":
		return gmChat(fmt.Sprintf("Recipe = %d", a.Recipes[63]), 4)
	case "checkmaxpphl":
		return gmChat(fmt.Sprintf("MaxPoolPetHaveLimit = %d", a.MaxPoolPetHaveLimit), 4)
	case "checkoinum":
		return gmChat(fmt.Sprintf("OriginalImageNumber = %d", a.OriginalImageNumber), 4)
	case "infobattle":
		return gmChat(fmt.Sprintf("DeadCount=%d DamageCount=%d KillPetCount=%d Penalty=%d ", a.DeadCount, a.DamageCount, a.KillPetCount, a.Penalty), 4) +
			gmChat(fmt.Sprintf("DeadPetCount=%d ResurrectPetCount=%d HealPetCount=%d CaptureCount=%d ", a.DeadPetCount, a.ResurrectPetCount, a.HealPetCount, a.CaptureCount), 4) +
			gmChat(fmt.Sprintf("FameGetTime=%d FameGetValue=%d FameAutoDownTime=%d NowTime=%d", a.FameGetTime, a.FameGetValue, a.FameAutoDownTime, int32(c.q.now.Unix())), 4)
	}
	return c.invalid()
}

func gmNumber(raw string) (int32, bool) {
	if strings.HasPrefix(raw, "-") {
		return 0, false
	}
	n, err := strconv.ParseInt(raw, 10, 32)
	return int32(n), err == nil
}

func (c *gmCall) globalFlag() string {
	op, temp := strings.CutPrefix(c.name, "t")
	bits, label := c.v.login.State.GlobalFlags[:], "Global"
	if temp {
		bits, label = c.v.vars.temporary[:], "Temporary"
	}
	id, ok := gmNumber(c.args)
	if !ok || int(id) >= len(bits)*32 {
		return c.fail("invalid flag index")
	}
	word := &bits[id/32]
	shift := id % 32
	before := *word >> shift & 1
	switch op {
	case "setglobalflg":
		*word |= 1 << shift
	case "resetglobalflg":
		*word &^= 1 << shift
	}
	after := *word >> shift & 1
	c.target += fmt.Sprintf(" temporary=%t flag=%d value=%d->%d", temp, id, before, after)
	return textPacket("Zd", fmt.Sprintf("%s flag %d = %d", label, id, after))
}

func (c *gmCall) eventFlag() string {
	flag, ok := gmNumber(c.args)
	if !ok || flag >= 1024 {
		return c.fail("invalid event flag")
	}
	a := &c.v.login.State
	bits, message := &a.EndEvents[flag/32], int32(605)
	if strings.HasSuffix(c.name, "nowflg") {
		bits, message = &a.CurrentEvents[flag/32], 607
	}
	mask := int32(1) << (flag % 32)
	before := *bits&mask != 0
	if !before {
		message++
	}
	if c.name[0] == 's' {
		*bits ^= mask
	} else {
		message += 4
	}
	c.target += fmt.Sprintf(" flag=%d value=%t->%t", flag, before, *bits&mask != 0)
	return textPacket("Zd", fmt.Sprintf(c.s.cfg.messages[message], flag))
}
