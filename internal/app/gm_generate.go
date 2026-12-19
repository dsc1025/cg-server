package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func (c *gmCall) clearMarks() string {
	first, end := 8, min(len(c.v.login.Items), int(c.v.login.State.ItemLimit))
	if c.args != "all" {
		slot, ok := gmNumber(c.args)
		if !ok || slot < 8 || int(slot) >= end {
			return c.fail("usage: [defaultitem slot|all]")
		}
		first, end = int(slot), int(slot)+1
	}
	return c.edit(func(l *character.Login) (string, bool) {
		view := inventoryView{c.s.cfg, l, int32(c.q.now.Unix())}
		var out strings.Builder
		count := 0
		for i := first; i < end; i++ {
			if item := l.Items[i]; item != nil {
				item.Mark("", "")
				count++
				out.WriteString(view.slots(c.v.inventoryPage, i))
			}
		}
		c.target += fmt.Sprintf(" first_slot=%d slots_cleared=%d", first, count)
		return out.String() + textPacket("Zd", "GM command completed."), true
	})
}

func (c *gmCall) autoItem() string {
	const usage = "usage: [addautoitem template-id level]"
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.fail(usage)
	}
	id, ok := gmNumber(args[0])
	level, valid := gmNumber(args[1])
	if !ok || !valid || level < 1 {
		return c.fail(usage)
	}
	s, v := c.s, c.v
	catalog := s.cfg.data.Items
	if catalog == nil {
		return c.fail("auto item template not found")
	}
	record, found := catalog.Auto[id]
	if !found {
		return c.fail("auto item template not found")
	}
	fields, ok := record.Generate(level, s.itemRoll)
	if !ok || s.world.FreeItemSlots() == 0 {
		return c.fail("item generation unavailable")
	}
	slot := freeInventory(&v.login, v.inventoryPage)
	if slot < 0 {
		return c.fail("item not granted")
	}
	return c.edit(func(l *character.Login) (string, bool) {
		l.Items[slot] = &character.Item{Fields: fields, Text: [13]string{0: record.Name, 1: record.Name, 6: "ITEM_DeleteTimeWatched"}, Enabled: true}
		c.target += fmt.Sprintf(" template=%d level=%d slot=%d", id, level, slot)
		var out string
		if (slot-8)/20 == v.inventoryPage {
			view := inventoryView{s.cfg, l, int32(c.q.now.Unix())}
			out = view.slots(v.inventoryPage, slot)
		}
		return out + textPacket("Zd", fmt.Sprintf(s.cfg.messages[587], record.Name)), true
	})
}

func (c *gmCall) randomItems() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	out, n := c.grantItems(0, 100, false, 0)
	if c.result != "ok" {
		return out
	}
	c.target += fmt.Sprintf(" granted=%d", n)
	if n == 0 {
		c.result = "no random items granted"
	} else if n < 100 && (freeInventory(&c.v.login, c.v.inventoryPage) < 0 || c.s.world.FreeItemSlots() == 0) {
		c.result = "partial random item grant"
	}
	return out + textPacket("Zd", fmt.Sprintf("Random items granted: %d.", n))
}
