package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
)

func (r *eventRun) weighted(text string, pet bool) (int32, int32, bool) {
	type option struct{ id, qty, weight int32 }
	var options []option
	var total int32
	for token := range strings.SplitSeq(text, ",") {
		key, rest, ok := strings.Cut(token, "%")
		id, valid := eventInt(key)
		if !ok || !valid || id <= 0 {
			return 0, 0, false
		}
		weight, count, hasCount := strings.Cut(rest, "$")
		w, valid := eventInt(weight)
		if !valid || w <= 0 || w > 2147483647-total || pet == hasCount {
			return 0, 0, false
		}
		q := int32(1)
		if hasCount {
			q, valid = eventInt(count)
			if !valid || q <= 0 {
				return 0, 0, false
			}
		}
		total += w
		options = append(options, option{id, q, w})
	}
	roll := r.itemRoll
	if pet {
		roll = r.petFactory.Roll
	}
	if roll == nil || total < 1 {
		return 0, 0, false
	}
	chosen := roll(1, int(total))
	if chosen > 0 {
		for _, opt := range options {
			chosen -= int(opt.weight)
			if chosen <= 0 {
				return opt.id, opt.qty, true
			}
		}
	}
	return 0, 0, false
}

func (r *eventRun) reward(line string) bool {
	for _, op := range []string{"givepet", "killpeth", "killpetl", "giveitem", "giveleak0item", "giveleak1item", "givetimeitem", "givestackitem", "killitemall", "killitem", "killleak0item", "killleak1item"} {
		text, found := strings.CutPrefix(line, op)
		if !found {
			continue
		}
		arg, notice, custom := strings.Cut(text, ",(")
		var msg string
		if custom {
			number, closing := strings.CutSuffix(notice, ")")
			id, ok := eventInt(number)
			var exists bool
			msg, exists = r.cfg.data.Messages[id]
			if !closing || !ok || !exists {
				return false
			}
		} else if strings.HasPrefix(op, "give") && op != "givepet" {
			msg = r.cfg.messages[1212]
		}
		qty, minutes := int32(1), int32(0)
		var id int32
		var ok bool
		if strings.HasPrefix(arg, "(") && strings.HasSuffix(arg, ")") && strings.HasPrefix(op, "give") {
			id, qty, ok = r.weighted(arg[1:len(arg)-1], op == "givepet")
		} else {
			parts := strings.Split(arg, ",")
			if len(parts) > 3 || len(parts) > 2 && op != "givetimeitem" || len(parts) > 1 && (op == "givepet" || op == "killitemall") {
				return false
			}
			id, ok = eventInt(parts[0])
			if ok && len(parts) >= 2 {
				qty, ok = eventInt(parts[1])
			} else if op == "killpetl" {
				qty = 9999
			}
			if ok && len(parts) == 3 {
				minutes, ok = eventInt(parts[2])
			}
		}
		if !ok || id < 0 || qty < 1 {
			return false
		}
		identified := int32(-1)
		if strings.Contains(op, "leak0") {
			identified = 0
		} else if strings.Contains(op, "leak1") || op == "givetimeitem" || op == "givestackitem" {
			identified = 1
		}
		switch op {
		case "givepet":
			if r.cfg.data.Enemies == nil {
				return false
			}
			index, exists := r.cfg.data.Enemies.Last[id]
			if !exists {
				return false
			}
			slot, packet := r.createPet(r.p, r.v, index, 0, r.now)
			if slot < 0 {
				return false
			}
			r.out.WriteString(packet)
		case "killpeth", "killpetl":
			if !custom {
				msg = r.cfg.messages[1213]
			}
			return r.removePet(id, qty, op == "killpeth", msg)
		default:
			if strings.HasPrefix(op, "give") {
				return r.giveItems(op, id, qty, identified, minutes, msg)
			}
			if !r.killItems(id, qty, identified, op == "killitemall") {
				return false
			}
		}
		if custom {
			return r.action("message" + strings.TrimSuffix(notice, ")"))
		}
		return true
	}
	return false
}

func (r *eventRun) inventory(slot int) {
	if (slot-8)/20 == r.v.inventoryPage {
		view := inventoryView{r.cfg, &r.v.login, int32(r.now.Unix())}
		r.out.WriteString(view.slots(r.v.inventoryPage, slot))
	}
}

func (r *eventRun) giveItems(op string, id, qty, identified, minutes int32, msg string) bool {
	l := &r.v.login
	now := int32(r.now.Unix())
	stack := op == "givestackitem"
	var name string
	if stack {
		items := r.cfg.data.Items
		if items == nil {
			return false
		}
		i, ok := items.Index[id]
		if !ok || items.Templates[i].Fields[10] < 2 {
			return false
		}
		maximum := items.Templates[i].Fields[10]
		for slot := 8; slot < min(len(l.Items), int(l.State.ItemLimit)) && qty > 0; slot++ {
			item := l.Items[slot]
			if item == nil || item.Fields[0] != id || item.Fields[63] == 0 || item.Fields[9] < 0 || item.Fields[9] >= maximum {
				continue
			}
			take := min(qty, maximum-item.Fields[9])
			item.Fields[9] += take
			qty -= take
			name = item.Text[1]
			r.inventory(slot)
		}
	}
	for qty > 0 {
		slot := freeInventory(l, r.v.inventoryPage)
		if slot < 0 || !r.world.HasItemSpace() {
			return false
		}
		item := character.NewItem(id, now, r.cfg.data, r.cfg.primary, r.itemRoll)
		if item == nil {
			return false
		}
		if identified >= 0 {
			item.Fields[63] = identified
		}
		if op == "givetimeitem" {
			item.Fields[68], item.Fields[69] = 1, now+minutes*60
		}
		delivered := int32(1)
		name = item.Text[0]
		if item.Fields[63] == 1 {
			name = item.Text[1]
			if item.Fields[10] > 1 {
				delivered = min(qty, item.Fields[10])
				item.Fields[9] = delivered
			}
		}
		if !r.world.EditAssets(r.v.presence, l, func(l *character.Login) bool {
			l.Items[slot] = item
			return true
		}) {
			return false
		}
		qty -= delivered
		if !stack && msg != "" {
			r.out.WriteString(textPacket("Zd", strings.Replace(msg, "%s", name, 1)))
		}
		r.inventory(slot)
	}
	if stack && msg != "" {
		r.out.WriteString(textPacket("Zd", strings.Replace(msg, "%s", name, 1)))
	}
	return true
}

func (r *eventRun) killItems(id, qty, identified int32, all bool) bool {
	var changed []int
	if !r.world.EditAssets(r.v.presence, &r.v.login, func(l *character.Login) bool {
		for slot := 8; slot < min(len(l.Items), int(l.State.ItemLimit)) && (all || qty > 0); slot++ {
			item := l.Items[slot]
			if item == nil || item.Fields[0] != id || identified >= 0 && (item.Fields[63] != 0) != (identified == 1) {
				continue
			}
			stack := int32(1)
			if item.Fields[10] > 1 {
				stack = item.Fields[9]
			}
			if !all && stack <= 0 {
				continue
			}
			if !all && stack > qty {
				item.Fields[9] -= qty
				qty = 0
			} else {
				l.Items[slot] = nil
				qty -= stack
			}
			changed = append(changed, slot)
		}
		return all || qty == 0
	}) {
		return false
	}
	for _, slot := range changed {
		r.inventory(slot)
	}
	return true
}

func (r *eventRun) removePet(id, level int32, high bool, msg string) bool {
	l := &r.v.login
	for slot := range 5 {
		pet := l.Pets[slot]
		if pet == nil || pet.Fields[69] != id || high && pet.Fields[8] < level || !high && pet.Fields[8] > level {
			continue
		}
		name := pet.Text[1]
		if name == "" {
			name = pet.Text[0]
		}
		text, ok := r.expand(msg, false)
		if !ok || !r.world.EditAssets(r.v.presence, l, func(l *character.Login) bool {
			delete(l.Pets, slot)
			if l.State.DefaultPet == int32(slot) {
				l.State.DefaultPet = -1
			}
			return true
		}) {
			return false
		}
		r.recallPet(r.v, slot)
		r.v.petEat[slot] = 0
		r.v.displayPet()
		packet, _ := r.petSlotPackets(inventoryView{r.cfg, l, int32(r.now.Unix())}, slot, false)
		r.out.WriteString(packet + textPacket("Zd", strings.Replace(text, "%s", name, 1)))
		return true
	}
	return false
}
