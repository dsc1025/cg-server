package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func (c *gmCall) deleteItems() string {
	v, s := c.v, c.s
	first, end, all := 8, min(len(v.login.Items), int(v.login.State.ItemLimit)), 0
	if c.args == "all" {
		all = 1
	} else {
		n, ok := gmNumber(c.args)
		if !ok || n < 8 || int(n) >= end {
			return c.fail("invalid backpack slot")
		}
		first, end = int(n), int(n)+1
	}
	c.target += fmt.Sprintf(" all=%d first_slot=%d", all, first)
	if all == 0 && v.login.Items[first] == nil {
		c.target += " removed_stacks=0"
		return c.fail("empty backpack slot")
	}
	removed := 0
	var out strings.Builder
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		view := inventoryView{s.cfg, l, int32(c.q.now.Unix())}
		for i := first; i < end; i++ {
			if l.Items[i] == nil {
				continue
			}
			l.Items[i] = nil
			removed++
			if (i-8)/20 == v.inventoryPage {
				out.WriteString(view.slots(v.inventoryPage, i))
			}
		}
		return true
	}) {
		return c.fail("item detach failed")
	}
	c.target += fmt.Sprintf(" removed_stacks=%d", removed)
	return out.String() + textPacket("Zd", fmt.Sprintf("Removed %d item stacks.", removed))
}

func (c *gmCall) deletePets() string {
	v, s := c.v, c.s
	first, end, all := 0, 5, 0
	if c.args == "all" {
		all = 1
	} else {
		n, ok := gmNumber(c.args)
		if !ok || n >= 5 {
			c.result = "invalid pet slot"
			return s.mailNotice(1856, "") + textPacket("Zd", "usage: delpet all or index(0-4)")
		}
		first, end = int(n), int(n)+1
	}
	var out string
	deleted, skipped := 0, 0
	for i := first; i < end; i++ {
		pet := v.login.Pets[i]
		if pet == nil {
			continue
		}
		if v.walk.battle || v.login.State.OtherFlags&0x40 != 0 || pet.Fields[56] != 0 {
			skipped++
			continue
		}
		if v.login.State.DefaultPet == int32(i) && v.walk.riding {
			out += s.dismount(c.p, v)
		}
		if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
			delete(l.Pets, i)
			if l.State.DefaultPet == int32(i) {
				l.State.DefaultPet = -1
			}
			return true
		}) {
			skipped++
			continue
		}
		deleted++
		v.petEat[i] = 0
		out += s.clearPetDisplay(c.p, v, i)
		empty, _ := s.petStatePackets(&v.login, i, false)
		out += s.mailNotice(1855, pet.Text[0]) + empty
	}
	c.target += fmt.Sprintf(" first_slot=%d all=%d deleted=%d skipped=%d", first, all, deleted, skipped)
	if skipped > 0 {
		c.result = "pet unavailable"
		return out + textPacket("Zd", fmt.Sprintf("deleted=%d skipped=%d (%s)", deleted, skipped, c.result))
	}
	if deleted == 0 {
		c.result = "empty"
	}
	return out
}
