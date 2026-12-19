package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"slices"
	"strings"
)

type ingredient struct {
	slot int
	need int32
}

func (s *server) ingredients(v *player, f [14]int32, args []string) ([]ingredient, int, int, bool) {
	l := &v.login
	dest, extra := freeInventory(l, v.inventoryPage), -1
	var slots []int
	for _, arg := range args[:min(6, len(args))] {
		n := itemNumber(arg)
		slot := int(n) + 20*v.inventoryPage
		if n < 8 || n >= 28 || slot >= len(l.Items) || l.Items[slot] == nil || slices.Contains(slots, slot) {
			continue
		}
		item := l.Items[slot]
		if item.Fields[63] == 0 || item.Fields[3] == 38 || item.Fields[3] == 39 {
			extra = slot
		} else if len(slots) < 5 {
			slots = append(slots, slot)
		}
	}
	var used []ingredient
	for i, id := range f[4:9] {
		need := max(1, f[9+i])
		if s.template(id) == nil {
			continue
		}
		found := false
		for j, slot := range slots {
			if slot < 0 {
				continue
			}
			item := l.Items[slot]
			if item.Fields[0] != id || item.Fields[9] < need {
				continue
			}
			if dest < 0 && item.Fields[9] == need {
				dest = slot
			}
			used = append(used, ingredient{slot, need})
			slots[j], found = -1, true
			break
		}
		if !found {
			return nil, -1, -1, false
		}
	}
	return used, extra, dest, true
}

func (s *server) applyMaterial(product, material *character.Item) {
	c := s.cfg.data.Crafting
	f := &product.Fields
	kind := uint32(f[3])
	id, mapped := c.Mappings[[2]int32{material.Fields[0], f[3]}]
	if !mapped || id < 0 {
		switch {
		case kind-56 <= 5:
			return
		case kind <= 6:
			id = material.Fields[48]
		case kind <= 14 || uint32(product.Category()) <= 4:
			id = material.Fields[49]
		case kind-15 <= 6 || uint32(product.Category()) <= 6:
			id = material.Fields[50]
		default:
			return
		}
	}
	m, ok := c.Materials[id]
	if !ok || id < 0 {
		return
	}
	for i, field := range [...]int{13, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 39, 40, 41, 42, 43, 44, 36, 37, 38} {
		mod := m.Modifiers[i]
		value := mod[1]
		if value != mod[2] {
			value = int32(s.itemRoll(int(min(mod[1], mod[2])), int(max(mod[1], mod[2]))))
		}
		if mod[0] == 0 {
			f[field] = int32(float64(100+value) * 0.01 * float64(f[field]))
		} else {
			f[field] += value
		}
	}
	f[65] = f[13]
}

func productionStats(a *character.State, id int32) (int32, int32, float64, float64) {
	switch id {
	case 215:
		return a.Dex, a.Intelligence, 0.5, 0.5
	case 216:
		return a.Dex, a.Intelligence, 0.34, 0.66
	}
	return a.Power, a.Dex, 0.34, 0.66
}

func applyCookingBonus(l *character.Login, product *character.Item) int {
	for slot, equipped := range l.Items[:min(8, len(l.Items))] {
		if equipped == nil || equipped.Fields[0] != 0x48c4 {
			continue
		}
		l.Items[slot] = nil
		var token string
		var value int32
		if n, _ := fmt.Sscanf(product.Text[3], "%31s", &token); n == 1 {
			if n, _ := fmt.Sscanf(token, "FP%d", &value); n == 1 {
				product.Text[3] = fmt.Sprintf("FP%d", value+10)
			}
		}
		return slot
	}
	return -1
}

func (s *server) produce(v *player, w *workRequest) (string, bool) {
	l, a, d := &v.login, &v.login.State, s.cfg.data
	skill := l.Skills[w.slot]
	args := strings.SplitN(w.argument, "|", 8)
	id := itemNumber(args[0])
	fail := w.result(false, "0|0|0|0|0|0|0|-1|")
	if d.Crafting == nil {
		return fail, true
	}
	var f [14]int32
	var rank, cost int32
	index, ok := d.Crafting.RecipeIndex[id]
	if ok && knowsRecipe(a, id) {
		f = d.Crafting.Recipes[index].Fields
		t := s.template(f[1])
		if t != nil {
			rank = t.Fields[11]
		}
		ok = t != nil && rank <= w.level
	} else {
		ok = false
	}
	if ok {
		cost = int32(float64(recipeCost(rank, w.level)) * float64(max(1, 100-skill.CostAdjustment)) * 0.01)
	}
	var out string
	if ok && skill.ID == 215 {
		for slot, item := range l.Items[:min(8, len(l.Items))] {
			if item != nil && item.Fields[0] == 0x48c5 {
				item.Fields[65]--
				if item.Fields[65] < 1 {
					l.Items[slot] = nil
					if l.Recalculate(d, s.cfg.primary) != nil {
						return "", false
					}
				}
				out += w.view.slots(v.inventoryPage, slot)
				cost = int32(float64(cost) * 0.9)
				break
			}
		}
	}
	var used []ingredient
	var extra, dest int
	success := false
	if ok {
		cost = max(1, cost)
		if a.ForcePoint < cost {
			return out + fail, true
		}
		if f[2] == skill.ID {
			used, extra, dest, success = s.ingredients(v, f, args[1:])
		}
	}
	if success && dest < 0 {
		return out + textPacket("Zd", s.cfg.messages[1273]) + fail, true
	}
	x, y, first, second := productionStats(a, skill.ID)
	if success && x <= 50 && y <= 50 && uint32(skill.ID-200) <= 16 {
		penalty := int32(float64(50-x)*first + float64(50-y)*second)
		limit := int32(float64(100-skill.ExperienceAdjustment) * 0.01 * float64(penalty))
		success = limit == 0 || int32(s.itemRoll(1, 1000)) > limit
	}
	var amount, productID int32
	var gain character.SkillGain
	var names strings.Builder
	image := int32(-1)
	if success {
		item := character.NewItem(f[1], w.view.now, d, s.cfg.primary, s.itemRoll)
		if item == nil {
			return "", false
		}
		productID, image = f[1], item.Fields[1]
		if extra >= 0 {
			s.applyMaterial(item, l.Items[extra])
		}
		selected := -1
		if w.assisted {
			selected = l.WorkPet(rank, 0, s.cfg.primary.Integer("usepettrainmax", 0) != 0)
		}
		food := skill.ID == 215 || skill.ID == 216
		var bonus float64
		if x >= 50 && y >= 50 {
			bonus = float64(x-50)*first + float64(y-50)*second
			if food && selected >= 0 {
				bonus = float64(int32(bonus) + 100)
			}
		}
		if food {
			if int32(s.itemRoll(1, 1000)) <= int32(bonus) && item.Fields[9] < item.Fields[10] {
				item.Fields[9]++
			}
		} else if uint32(skill.ID-200) <= 14 {
			field := 18
			if skill.ID > 206 {
				field = 19
			}
			item.Fields[field] = int32(float32(item.Fields[field]) * float32(1+bonus*0.001))
		}
		if selected >= 0 {
			pet := l.Pets[selected]
			if !food || s.itemRoll(0, 4) == 0 {
				out += s.consumeCrystal(v, w.view)
			}
			if !food {
				item.Fields[77] = pet.Fields[69]
			}
			if item.Fields[11] >= 0 {
				pet.Fields[10] = max(0, pet.Fields[10]-item.Fields[11]*8)
				out += maskedNumbers("IsSy "+protocol.Number(int32(selected)), 0x20, pet.Fields[10])
			}
		}
		if skill.ID == 215 {
			if slot := applyCookingBonus(l, item); slot >= 0 {
				out += w.view.slots(v.inventoryPage, slot)
			}
		}
		item.Fields[63], item.Fields[64] = 1, 1
		if extra < 0 {
			item.Fields[4] |= 8
		} else {
			names.WriteString(prepared(l.Items[extra].Text[1], 127))
			names.WriteByte('|')
			l.ConsumeItem(extra)
			out += w.view.slots(v.inventoryPage, extra)
		}
		for _, u := range used {
			m := l.Items[u.slot]
			names.WriteString(prepared(m.Text[1], 127))
			if u.need >= 2 {
				fmt.Fprint(&names, u.need)
			}
			names.WriteByte('|')
			m.Fields[9] -= u.need
			if m.Fields[9] == 0 {
				l.Items[u.slot] = nil
			}
			out += w.view.slots(v.inventoryPage, u.slot)
		}
		l.Items[dest] = item
		out += w.view.slots(v.inventoryPage, dest)
		var packet string
		amount, gain, packet, ok = s.workGain(v, w, rank, f[3])
		if !ok {
			return "", false
		}
		out += packet
	}
	activity := a.WorkFame(w.def, rank, w.level, s.cfg.primary.Integer("maxfame", 200999), success, false, true)
	if a.JobAncestry == w.def.Fields[16] {
		packet, valid := s.itemTitles(l)
		if !valid {
			return "", false
		}
		out += packet
	}
	if l.Recalculate(d, s.cfg.primary) != nil {
		return "", false
	}
	a.ForcePoint -= cost
	packet, injured := s.workInjury(v, w, true)
	if injured < 0 {
		return "", false
	}
	out += packet + workStatus(l, gain, true)
	return out + w.result(success, fmt.Sprintf("%d|%d|%d|0|0|0|%d|%d|%s", amount, activity, productID, injured, image, names.String())), true
}
