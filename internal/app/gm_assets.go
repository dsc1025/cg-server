package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"strconv"
	"strings"
	"time"
)

func (c *gmCall) itemInfo() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	l := &c.v.login
	bank := c.name == "pooliteminfo"
	label, limit := "Inventory", min(len(l.Items), int(l.State.ItemLimit))
	if bank {
		label, limit = "Bank", min(c.v.limits.BankItems, int(l.State.MaxPoolItemHaveLimit))
	}
	limit = max(0, limit)
	var out, row strings.Builder
	for i := 0; i < limit; i++ {
		var item *character.Item
		if bank {
			item = l.Bank[i]
		} else {
			item = l.Items[i]
		}
		name := ""
		if item != nil {
			name = item.Text[0]
			if item.Fields[63] != 0 {
				name = item.Text[1]
			}
		}
		fmt.Fprintf(&row, "%d:%s ", i, name)
		if len(name) >= 32 || row.Len() >= 256 {
			return out.String() + c.fail("invalid item name")
		}
		if i%4 == 3 || i == limit-1 {
			out.WriteString(textPacket("Zd", row.String()))
			row.Reset()
		}
	}
	return out.String() + textPacket("Zd", fmt.Sprintf("%s slots listed: %d.", label, limit))
}

func (c *gmCall) addItem() string {
	const invalid = "invalid item or character state"
	full := c.name == "additemmax"
	raw, rest, pair := strings.Cut(c.args, " ")
	qty := 1
	if pair {
		count, err := strconv.ParseInt(raw, 10, 32)
		if err != nil || count < 1 && !full {
			return c.fail(invalid)
		}
		qty = max(1, int(count))
		raw = strings.TrimLeft(rest, " ")
	}
	id, ok := gmNumber(raw)
	if !ok {
		return c.fail(invalid)
	}
	out, granted := c.grantItems(id, qty, full, 0)
	if c.result != "ok" {
		return out
	}
	c.target += fmt.Sprintf(" item=%d granted=%d/%d", id, granted, qty)
	if granted == 0 {
		c.result = "item not granted"
	} else if granted < qty {
		c.result = "partial item grant"
	}
	label := "items"
	if full {
		label = "full stacks"
	}
	return out + textPacket("Zd", fmt.Sprintf("Granted %d of %d %s (ID %d).", granted, qty, label, id))
}

func (c *gmCall) grantItems(id int32, qty int, full bool, material int32) (string, int) {
	s, v := c.s, c.v
	granted := 0
	var notice string
	out := c.edit(func(l *character.Login) (string, bool) {
		view := inventoryView{s.cfg, l, int32(c.q.now.Unix())}
		var packets strings.Builder
		available := s.world.FreeItemSlots()
		random := c.name == "addranditem"
		var pending []int32
		for attempt := 0; attempt < qty && granted < available; attempt++ {
			slot := freeInventory(l, v.inventoryPage)
			if slot < 0 {
				break
			}
			if random {
				catalog := s.cfg.data.Items
				if catalog == nil || len(catalog.Templates) == 0 || s.itemRoll == nil {
					break
				}
				n := s.itemRoll(0, len(catalog.Templates)-1)
				if n < 0 || n >= len(catalog.Templates) {
					break
				}
				var ok bool
				id, ok = s.world.SampleItemID(n, pending)
				if !ok {
					continue
				}
			}
			item := character.NewItem(id, view.now, s.cfg.data, s.cfg.primary, s.itemRoll)
			if item == nil {
				if random {
					continue
				}
				break
			}
			if material > 0 {
				item.Fields[63], item.Fields[9] = 1, material
			}
			name := item.Text[0]
			if item.Fields[63] == 1 {
				name = item.Text[1]
			}
			format, exists := s.cfg.messages[1212]
			if !exists || len(name) >= 32 {
				break
			}
			msg := fmt.Sprintf(format, name)
			if len(msg) >= 1024 {
				break
			}
			if full {
				item.Fields[9] = item.Fields[10]
			}
			l.Items[slot] = item
			if random {
				pending = append(pending, item.Fields[0])
			}
			packets.WriteString(textPacket("Zd", msg))
			if (slot-8)/20 == v.inventoryPage {
				packets.WriteString(view.slots(v.inventoryPage, slot))
			} else {
				item.StartTimer(s.cfg.data.Crafting, view.now)
			}
			granted++
		}
		if granted != 0 {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return "", false
			}
			status, err := characterSummary(l, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))), false)
			if err != nil {
				return "", false
			}
			packets.WriteString(status)
			rec, err := s.playerRecord(v)
			if err != nil {
				return "", false
			}
			notice = textPacket("nsY", rec) + v.injuryPacket()
		}
		return packets.String(), true
	})
	if c.result != "ok" {
		return out, 0
	}
	if notice != "" {
		s.nearbyPacket(c.p.recipient, c.p, notice)
	}
	return out, granted
}

func (c *gmCall) createPet(index int, level int32) (int, string) {
	return c.s.createPet(c.p, c.v, index, level, c.q.now)
}

func (s *server) createPet(p *link, v *player, index int, level int32, now time.Time) (int, string) {
	slot := 0
	for slot < 5 && v.login.Pets[slot] != nil {
		slot++
	}
	if slot == 5 {
		return -1, ""
	}
	pet := s.petFactory.NewPet(index, level, 0, now)
	if pet == nil {
		return -1, ""
	}
	var packet string
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		if l.Pets == nil {
			l.Pets = make(map[int]*character.Pet)
		}
		l.Pets[slot] = pet
		pet.Text[3], pet.Text[4], pet.Fields[48] = l.State.CDKey, l.State.Name, l.State.Registration
		if l.RecalculatePet(slot, s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		status, err := petStatus(l, slot, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
		if err != nil {
			return false
		}
		skills, err := petSkills(l, slot, s.cfg.data, s.itemRoll)
		if err != nil {
			return false
		}
		packet = status + skills
		preview := p.stream
		_, err = preview.Encode([]byte(packet), s.dict, false)
		return err == nil
	}) {
		return -1, ""
	}
	v.petEat[slot] = 0
	return slot, packet
}

func (c *gmCall) grantPet() string {
	d := c.s.cfg.data.Enemies
	vacant := 0
	for i := range 5 {
		if c.v.login.Pets[i] == nil {
			vacant++
		}
	}
	if c.name == "makepet" {
		id, ok := gmNumber(c.args)
		if !ok {
			return c.fail("invalid pet ID or character state")
		}
		c.target += fmt.Sprintf(" pet_id=%d", id)
		if vacant == 0 {
			return c.fail("pet slots full")
		}
		if d != nil {
			if index, found := d.Last[id]; found {
				if slot, packet := c.createPet(index, 0); slot >= 0 {
					return packet + textPacket("Zd", fmt.Sprintf("Pet ID %d added to slot %d.", id, slot+1))
				}
			}
		}
		return c.fail("pet not created")
	}
	roll := c.s.petFactory.Roll
	if c.args != "" || d == nil || len(d.Enemies) == 0 || roll == nil {
		return c.fail("invalid arguments or pet generation unavailable")
	}
	granted := 0
	var out string
	for granted < vacant {
		var level int32
		if granted < len(d.Enemies) {
			f := &d.Enemies[granted].Fields
			level = int32(roll(int(min(f[2], f[3])), int(max(f[2], f[3]))))
		}
		index := roll(0, len(d.Enemies)-1)
		slot, packet := c.createPet(index, level)
		if slot < 0 {
			break
		}
		c.target += fmt.Sprintf(" pet_id=%d", d.Enemies[index].Fields[0])
		out += packet
		granted++
	}
	c.target += fmt.Sprintf(" pets=%d/%d", granted, vacant)
	switch {
	case vacant == 0:
		c.result = "pet slots full"
	case granted == 0:
		c.result = "pet not created"
	case granted < vacant:
		c.result = "partial pet grant"
	}
	return out + textPacket("Zd", fmt.Sprintf("Added %d of %d pets. %s.", granted, vacant, c.result))
}
