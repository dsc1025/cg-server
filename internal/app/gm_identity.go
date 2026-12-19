package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
	"strconv"
	"strings"
)

func (c *gmCall) saveCharacter() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	if c.v.checkpoint != nil {
		c.result = "already pending"
		return textPacket("Zd", "Character save already pending.")
	}
	if c.v.unavailable || c.v.guildWrite != nil {
		return c.fail("character unavailable for save")
	}
	p := c.s.saves
	if p == nil || p.queue == nil || p.db == nil || p.players[c.p.entry.ID] != c.v || !p.checkpoint(c.p.entry.ID) || c.v.checkpoint == nil {
		return c.fail("save submission failed")
	}
	c.result = "queued"
	return textPacket("Zd", "Character save queued.")
}

func (c *gmCall) face() string {
	a := &c.v.login.State
	before := a.FaceImageNumber
	var out string
	if c.args != "" {
		n, err := strconv.ParseInt(c.args, 10, 32)
		if err != nil {
			return c.fail("invalid face image number")
		}
		if n > 0 {
			a.FaceImageNumber = int32(n)
			out = maskedNumbers("UU", 0x10000, int32(n))
		}
	}
	c.target += fmt.Sprintf(" face=%d->%d", before, a.FaceImageNumber)
	return out + textPacket("Zd", fmt.Sprintf("FaceImageNumber = %d (ok)", a.FaceImageNumber))
}

func (c *gmCall) personalTitle() string {
	d, l := c.s.cfg.data, &c.v.login
	id, ok := gmNumber(c.args)
	if _, found := d.Growth.Titles[id]; !ok || !found {
		return c.fail("invalid title id")
	}
	c.target += fmt.Sprintf(" title=%d", id)
	before, titles := l.State, l.Titles
	reason := ""
	if c.name == "deltitle" {
		if !l.RemoveTitle(id) {
			reason = "title not owned"
		}
	} else if slices.ContainsFunc(l.Titles[:], func(t character.Title) bool { return t.ID == id }) {
		reason = "title already owned"
	} else if !l.AddTitle(d.Growth.Titles, id) {
		reason = "title list full"
	}
	packet, err := titlePacket(l, d)
	if err != nil {
		l.State, l.Titles = before, titles
		return c.fail("title refresh failed")
	}
	if reason != "" {
		return packet + c.fail(reason)
	}
	return packet + textPacket("Zd", "GM command completed.")
}

func (c *gmCall) itemStamp() string {
	items := c.v.login.Items
	now := int32(c.q.now.Unix())
	args := strings.Fields(c.args)
	if c.name == "addstampcnt" {
		const usage = "usage: [addstampcnt item-id delta]"
		if len(args) != 2 {
			return c.fail(usage)
		}
		id, ok := gmNumber(args[0])
		delta, err := strconv.ParseInt(args[1], 10, 32)
		if !ok || err != nil {
			return c.fail(usage)
		}
		for i := 8; i < len(items); i++ {
			it := items[i]
			if it == nil || it.Fields[0] != id {
				continue
			}
			if it.Fields[3] != 48 {
				return c.fail("invalid item type")
			}
			before := it.Fields[71]
			it.Fields[71] += int32(delta)
			it.Fields[67] = now
			c.target += fmt.Sprintf(" item=%d slot=%d stampcount=%d->%d", id, i, before, it.Fields[71])
			return textPacket("Zd", fmt.Sprintf("bag slot %d: stampcount %d -> %d", i-8, before, it.Fields[71]))
		}
		return c.fail("item not found")
	}
	if len(args) == 0 || c.name != "createtime" && len(args) != 1 {
		return c.fail("invalid inventory slot")
	}
	idx, ok := gmNumber(args[0])
	if !ok {
		return c.fail("invalid inventory slot")
	}
	i := int(idx)
	c.target += fmt.Sprintf(" slot=%d", i)
	if c.name == "hanko" {
		if i >= len(items) || items[i] == nil {
			return c.fail("empty or ineligible item")
		}
		status, out := c.s.stampSlot(c.p, c.v, i, now)
		if status != handled {
			return c.fail("stamp or inventory update failed")
		}
		if len(out) == 0 {
			return c.fail("empty or ineligible item")
		}
		return string(out) + textPacket("Zd", "GM command completed.")
	}
	if i >= len(items) {
		return c.fail("invalid inventory slot")
	}
	it := items[i]
	if it == nil {
		if c.name == "stampcount" {
			return c.fail("empty slot")
		}
		return c.fail("empty or invalid item")
	}
	name := it.Text[0]
	if it.Fields[63] != 0 {
		name = it.Text[1]
	}
	if c.name == "stampcount" {
		if it.Fields[3] != 48 {
			return c.fail("invalid item type")
		}
		return textPacket("Zd", fmt.Sprintf("(%s)stampcount: %d", name, it.Fields[71]))
	}
	before := it.Fields[67]
	minutes := (now - before) / 60
	if len(args) > 1 {
		n, err := strconv.ParseInt(args[1], 10, 32)
		if err != nil || len(args) != 2 {
			return c.fail("invalid minutes")
		}
		minutes = max(0, int32(n))
		it.Fields[67] = now - minutes*60
	}
	c.target += fmt.Sprintf(" item=%d creation_time=%d->%d", it.Fields[0], before, it.Fields[67])
	return textPacket("Zd", fmt.Sprintf("%s: %d minutes.", name, minutes))
}
