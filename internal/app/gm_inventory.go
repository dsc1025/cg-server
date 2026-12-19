package app

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func (c *gmCall) wear() string {
	c.target = "battle equipment wear"
	args := strings.Fields(c.args)
	var values [4]int32
	if len(args) != len(values) {
		return c.fail("invalid wear parameters")
	}
	for i, arg := range args {
		n, err := strconv.ParseInt(arg, 10, 32)
		if err != nil {
			return c.fail("invalid wear parameters")
		}
		values[i] = int32(n)
	}
	if !c.s.wear.Configure(c.name == "setdowndurper", values) {
		return c.fail("invalid wear parameters")
	}
	p, d := c.s.wear.Values()
	return textPacket("Zd", fmt.Sprintf("Wear: %.3f%% (%d), %.3f%% (%d), %.3f%% (%d%%), %.3f%% (%d%%).",
		float64(p[0])/1000, d[0], float64(p[1])/1000, d[1], float64(p[2])/1000, d[2], float64(p[3])/1000, d[3]))
}

func (c *gmCall) itemField() string {
	v := c.v
	l := &v.login
	limit := min(len(l.Items), int(l.State.ItemLimit))
	all := c.name == "setallleaklv"
	field, label, reason := 63, "identified", "invalid slot or identification flag"
	if c.name == "setdur" {
		field, label, reason = 65, "durability", "invalid slot or durability"
	}
	first, end, value := 0, limit, int32(1)
	if all {
		if c.args != "" {
			return c.fail("unexpected arguments")
		}
	} else {
		args := strings.Fields(c.args)
		if len(args) != 2 {
			return c.fail(reason)
		}
		slot, ok := gmNumber(args[0])
		n, err := strconv.ParseInt(args[1], 10, 32)
		if !ok || int(slot) >= limit || err != nil {
			return c.fail(reason)
		}
		first, end = int(slot), int(slot)+1
		item := l.Items[first]
		if item == nil {
			return c.fail("empty item slot")
		}
		if field == 65 {
			value = min(int32(n), item.Fields[13])
		} else if n == 0 {
			value = 0
		}
		c.target += fmt.Sprintf(" slot=%d %s=%d->%d", slot, label, item.Fields[field], value)
	}
	occupied, changed := 0, 0
	var out strings.Builder
	if !c.s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		view := inventoryView{c.s.cfg, l, int32(c.q.now.Unix())}
		for i := first; i < end; i++ {
			item := l.Items[i]
			if item == nil {
				continue
			}
			occupied++
			if item.Fields[field] != value {
				changed++
			}
			item.Fields[field] = value
			item.StartTimer(view.cfg.data.Crafting, view.now)
			if i < 8 || (i-8)/20 == v.inventoryPage {
				out.WriteString(view.slots(v.inventoryPage, i))
			}
		}
		return true
	}) {
		return c.fail("inventory unavailable")
	}
	if all {
		c.target += fmt.Sprintf(" items=%d newly_identified=%d", occupied, changed)
		return out.String() + textPacket("Zd", fmt.Sprintf("Newly identified items: %d.", changed))
	}
	return out.String() + textPacket("Zd", fmt.Sprintf("Item %s: %d.", label, value))
}

func (c *gmCall) sortItems() string {
	v := c.v
	limit := int(v.login.State.ItemLimit)
	var out strings.Builder
	if limit < 8 || limit > len(v.login.Items) || !c.s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		character.PackBackpack(l.Items[8:limit])
		view := inventoryView{c.s.cfg, l, int32(c.q.now.Unix())}
		for i := 8; i < limit; i++ {
			out.WriteString(view.slots(v.inventoryPage, i))
		}
		return true
	}) {
		return c.fail("backpack unavailable")
	}
	return out.String() + textPacket("Zd", "Itembox Sort OK")
}
