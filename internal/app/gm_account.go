package app

import (
	"slices"
	"strings"
)

func (c *gmCall) debuggerList() string {
	name := strings.Trim(c.args, " ")
	add := c.name == "adddebug"
	if name == "" || len(name) > 23 || strings.Contains(name, " ") {
		if add {
			return c.fail("usage: [adddebug account]")
		}
		return c.fail("usage: [deldebug account|all]")
	}
	c.target = "debugger=" + name
	r := &c.s.registration
	switch {
	case add:
		if len(r.debug) >= 100 {
			return c.fail("debugger list update failed")
		}
		r.debug = append(r.debug, name)
	case name == "all":
		r.debug = nil
	default:
		i := slices.Index(r.debug, name)
		if i < 0 {
			return c.fail("debugger list update failed")
		}
		r.debug = slices.Delete(r.debug, i, i+1)
	}
	return textPacket("Zd", "GM command completed.")
}

type gmAccountStore interface {
	versionStore
	lookupStore
	moveStore
}

func (c *gmCall) account() string {
	s, db := c.s, c.s.gmStore
	if db == nil || s.saves == nil || s.saves.queue == nil || s.accountActor(c.p.entry, true) != c.p {
		return c.fail("account queue unavailable")
	}
	args := strings.FieldsFunc(c.args, func(r rune) bool { return r == ' ' })
	var result string
	switch c.name {
	case "cdkeysearch", "isaosearch", "changeisaoid":
		if len(args) == 0 || c.name == "changeisaoid" && len(args) < 2 {
			c.result = "missing argument"
			id := int32(1797)
			if c.name == "isaosearch" {
				id = 1801
			} else if c.name == "changeisaoid" {
				id = 1799
			}
			reply := gmChat(s.cfg.messages[id], 4)
			if id == 1799 {
				reply += gmChat("         n1:CDKEY", 0)
			}
			return reply + textPacket("Zd", s.cfg.messages[id+1])
		}
		c.target = "lookup=" + args[0]
		result = s.lookupTask(db, c.p.entry, true, c.name, args)
	case "movechar":
		if len(args) >= 3 {
			c.target = "from=" + args[0] + " to=" + args[2]
		}
		result = s.moveTask(db, c.p.entry, true, args)
		if strings.HasPrefix(result, "usage:") {
			c.result = "invalid arguments"
			reply := gmChat(s.cfg.messages[1814], 4)
			for i := int32(1815); i <= 1817; i++ {
				reply += gmChat(s.cfg.messages[i], 0)
			}
			return reply + textPacket("Zd", s.cfg.messages[1818])
		}
	default:
		result = s.versionTask(db, c.p.entry, true, c.name, args, c.q.now)
	}
	if result == "queued" {
		c.result = result
		switch c.name {
		case "cdkeysearch", "isaosearch", "movechar":
			return ""
		default:
			return textPacket("Zd", result)
		}
	}
	if result == "account queue unavailable" || result == "source and destination accounts are identical" || result == "MoveChar failed." {
		c.result = result
		return textPacket("Zd", result)
	}
	if result == "expected account version 0-8" {
		var reply strings.Builder
		for i := int32(1803); i <= 1812; i++ {
			reply.WriteString(gmChat(s.cfg.messages[i], 0))
		}
		return reply.String() + c.fail(result)
	}
	if result == "" {
		return c.invalid()
	}
	return c.fail(result)
}
