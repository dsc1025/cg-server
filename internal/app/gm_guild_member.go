package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
)

func (c *gmCall) guildMember() string {
	s, v := c.s, c.v
	id := v.login.State.GuildID
	g := s.guilds[id]
	var m storage.GuildMember
	var transfer *storage.GuildTransfer
	var demote map[character.Key]int32
	after := int32(-1)
	usage := func() string {
		for _, cmd := range c.menu {
			if cmd.name == c.name {
				return c.fail("usage: " + cmd.usage)
			}
		}
		return c.invalid()
	}
	success := "GM command completed."
	switch c.name {
	case "changetitle":
		args := strings.Fields(c.args)
		if len(args) != 3 || len(args[0]) >= 32 {
			return usage()
		}
		reg, ok := gmNumber(args[1])
		title, valid := gmNumber(args[2])
		if !ok || !valid || reg < 0 || title < 0 || title >= 32 {
			return usage()
		}
		key := character.Key{Account: character.AccountID(args[0]), Registration: reg}
		g = nil
		for _, candidate := range s.guilds {
			if member := guildIdentity(candidate, key); member != nil {
				g, m = candidate, *member
				break
			}
		}
		if g == nil {
			return c.fail("guild member not found")
		}
		after = title
		if title == 0 {
			demote = make(map[character.Key]int32)
			for _, row := range g.Members {
				if row.Key != key && row.Title == 0 {
					demote[row.Key] = row.Sequence
				}
			}
		}
		c.target = fmt.Sprintf("guild=%d account=%s registration=%d title=%d demoted=%d", g.ID, key.Account, reg, title, len(demote))
		success = fmt.Sprintf("Guild %.32s: %.32s title=%d (%.32s). ok", g.Name, m.Name, title, g.Titles[title])
		if m.Title == title && len(demote) == 0 {
			return textPacket("Zd", success)
		}
	case "addGuildMember":
		n, ok := gmNumber(c.args)
		if !ok {
			return usage()
		}
		g = s.guilds[n]
		c.target += fmt.Sprintf(" guild=%d", n)
		if g == nil {
			return c.fail("guild not found")
		}
		if id != -1 {
			c.result = "already in guild"
			return s.mailNotice(2212, v.login.State.Name)
		}
		if len(g.Members) >= 100 {
			c.result = "guild full"
			return s.mailNotice(2213, v.login.State.Name)
		}
		m, ok = s.newGuildMember(g, v)
		if !ok {
			return c.fail("member unavailable")
		}
		after = 31
	case "delGuildMember":
		if c.args != "" {
			n, ok := gmNumber(c.args)
			if !ok {
				return usage()
			}
			c.target = fmt.Sprintf("character=%d", n)
			v = nil
			for _, slot := range s.slots {
				if t := s.observer(s.links[slot]); t != nil && t.presence.Actor.Number() == int(n) {
					v = t
					break
				}
			}
			if v == nil {
				return c.fail("character not online")
			}
		}
		current, row := s.membership(v)
		if row == nil {
			return c.fail("not a guild member")
		}
		g, m = current, *row
		c.target += fmt.Sprintf(" guild=%d", g.ID)
	default:
		args := strings.Fields(c.args)
		if c.name == "allocationTitle" {
			if len(args) != 2 {
				return usage()
			}
			title, ok := gmNumber(args[0])
			if !ok || title >= 32 {
				return usage()
			}
			after = title
			args = args[1:]
		}
		if len(args) != 1 {
			return usage()
		}
		seq, ok := gmNumber(args[0])
		if !ok {
			return usage()
		}
		c.target = fmt.Sprintf("guild=%d sequence=%d", id, seq)
		if g == nil {
			return c.fail("guild not found")
		}
		found := false
		for _, row := range g.Members {
			if row.Sequence == seq && row.Title >= 0 && row.Title < 32 {
				m = row
				found = true
				break
			}
		}
		if c.name == "changeMaster" {
			_, actor := s.membership(v)
			if !found || actor == nil {
				return c.fail("member unavailable")
			}
			success = fmt.Sprintf("Guild %d master: %s. ok", id, m.Name)
			if actor.Key == m.Key && g.Leader == m.Key {
				return textPacket("Zd", success)
			}
			transfer = &storage.GuildTransfer{Leader: g.Leader, Actor: *actor}
			after = 0
		} else if !found {
			return c.fail("member not found")
		} else if c.name == "allocationTitle" {
			c.target += fmt.Sprintf(" title=%d->%d", m.Title, after)
			success = fmt.Sprintf("Member %s: title %d -> %d. ok", m.Name, m.Title, after)
			if m.Title == after {
				return textPacket("Zd", success)
			}
		} else {
			success = fmt.Sprintf("Guild %d: member %d removed, remaining %d. ok", id, seq, len(g.Members)-1)
		}
	}
	change := storage.GuildChange{Member: m.Key, Sequence: m.Sequence, Before: m.Title, After: after, Transfer: transfer, Admin: true}
	change.Demote = demote
	report := func(ok bool) {
		status, reply := "ok", success
		if !ok {
			status = "guild member update failed"
			reply = "GM command failed: " + status + "."
		}
		s.cfg.events.print("[GM] account=%q registration=%d command=%s target=%q result=%q", c.v.lock.Key.Account, c.v.lock.Key.Registration, c.name, c.target, status)
		if s.observer(c.p) == c.v {
			s.sendSelection(c.p, []byte(textPacket("Zd", reply)))
		}
	}
	if !s.submitGuildChange(g, change, func() {
		if transfer != nil {
			g.Leader = m.Key
		}
		s.applyMember(g, m, after, c.q.now, nil)
		for _, row := range g.Members {
			if _, ok := demote[row.Key]; ok {
				s.applyMember(g, row, 31, c.q.now, nil)
			}
		}
		if transfer != nil && transfer.Actor.Key != m.Key {
			s.applyMember(g, transfer.Actor, m.Title, c.q.now, nil)
		}
		report(true)
	}, func() { report(false) }) {
		return c.fail("guild update unavailable")
	}
	c.result = "queued"
	return ""
}
