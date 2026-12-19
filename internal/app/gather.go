package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
)

func (s *server) template(id int32) *resource.Template {
	items := s.cfg.data.Items
	if items == nil {
		return nil
	}
	index, found := items.Index[id]
	if !found || index < 0 || index >= len(items.Templates) {
		return nil
	}
	return &items.Templates[index]
}

func (s *server) gatherTarget(v *player, w *workRequest, pet bool) (int32, bool) {
	l := &v.login
	skill := l.Skills[w.slot]
	area := v.techArea(s.cfg.data, skill.ID)
	if area.best < 0 || len(area.indices) == 0 {
		return -1, false
	}
	base := max(0, s.cfg.data.Areas[area.best].Fields[11])
	var choices [][2]int32
	var total int32
	for _, i := range area.indices {
		f := s.cfg.data.Areas[i].Fields
		if f[32] > 0 && !slices.ContainsFunc(l.Items, func(item *character.Item) bool {
			return item != nil && item.Fields[0] == f[32]
		}) {
			continue
		}
		for j, id := range f[12:22] {
			t := s.template(id)
			if t == nil || t.Fields[11] <= 0 || t.Fields[11] > w.level {
				continue
			}
			total += f[22+j]
			choices = append(choices, [2]int32{id, total})
			if len(choices) >= 32 {
				break
			}
		}
	}
	total += base
	if len(choices) == 0 {
		return -1, false
	}
	a := &l.State
	stat := a.Dex
	if w.tech.Text[1] == "TECH_Lumb" {
		stat = a.Power
	}
	threshold := int32(float64(total*a.Injury)*0.01 + float64(base))
	threshold = int32(float64(500-a.Intelligence-stat) * 0.002 * float64(threshold))
	threshold = int32(float64(100-skill.ExperienceAdjustment) * 0.01 * float64(threshold))
	if pet {
		threshold = int32(float64(threshold) - float64(threshold)*0.1)
	}
	roll := int32(s.itemRoll(1, int(total)-1))
	if roll > threshold {
		for _, choice := range choices {
			if choice[1] > roll-threshold {
				return choice[0], true
			}
		}
	}
	return -1, true
}

func (s *server) workInjury(v *player, w *workRequest, production bool) (string, int) {
	if w.level <= 1 {
		return "", 0
	}
	threshold, scale := s.cfg.primary.Integer("gatherinjuryrate", 200), 5
	if production {
		threshold, scale = s.cfg.primary.Integer("mergeinjuryrate", 100), 10
	}
	if int32(s.itemRoll(1, 100000)) > threshold {
		return "", 0
	}
	l := &v.login
	if !production {
		for slot, item := range l.Items[:min(8, len(l.Items))] {
			if item == nil || item.Text[5] != "ITEM_initSacrifice" && item.Text[5] != "IiSc" {
				continue
			}
			item.Fields[70]--
			if item.Fields[70] < 1 {
				l.Items[slot] = nil
				if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
					return "", -1
				}
				return w.view.slots(v.inventoryPage, slot) + periodicStatus(l), 0
			}
			return w.view.slots(v.inventoryPage, slot), 0
		}
	}
	l.State.Injury = min(100, l.State.Injury+int32(s.itemRoll(1, min(50, int(w.level)*scale))))
	packet, ok := s.injuryUpdate(v, w)
	if !ok {
		return "", -1
	}
	return packet, 1
}

func (s *server) gather(v *player, w *workRequest) (string, bool) {
	l, a := &v.login, &v.login.State
	fail := w.result(false, "0|0|0|0|0|0|-1|0")
	dest := freeInventory(l, v.inventoryPage)
	if dest < 0 {
		return textPacket("Zd", s.cfg.messages[1273]) + fail, true
	}
	cost := max(1, int32(float64(max(1, 100-l.Skills[w.slot].CostAdjustment))*0.01))
	if a.ForcePoint < cost {
		return textPacket("Zd", s.cfg.messages[775]) + fail, true
	}
	selected := l.WorkPet(0, -1, s.cfg.primary.Integer("usepettrainmax", 0) != 0)
	id, valid := s.gatherTarget(v, w, selected >= 0)
	if !valid {
		return fail, true
	}
	var out, name string
	var amount, levelUp, assisted int32
	var gain character.SkillGain
	image := int32(-1)
	if id >= 0 {
		item := character.NewItem(id, w.view.now, s.cfg.data, s.cfg.primary, s.itemRoll)
		if item == nil {
			return fail, true
		}
		f := &item.Fields
		rank := f[11]
		if selected >= 0 && rank > 0 {
			pet := l.Pets[selected]
			diff := rank - l.RidingLevel()
			if (diff == 0 || (diff == -1 || diff == 1) && s.itemRoll(1, 2) == 1) && pet.Fields[10] >= rank*2 {
				pet.Fields[10] -= rank * 2
				out += maskedNumbers("IsSy "+protocol.Number(int32(selected)), 0x20, pet.Fields[10])
				if s.itemRoll(1, 20) == 1 {
					out += s.consumeCrystal(v, w.view)
				}
				assisted = 1
			}
		}
		if a.Power < 50 && a.Dex < 50 {
			n := int32(float64(50-a.Power)*0.84 + float64(50-a.Dex)*0.16)
			if n <= int32(s.itemRoll(1, 10000)) && f[9] > 1 {
				f[9]--
			}
		} else if a.Power > 50 && a.Dex > 50 {
			n := int32(float64(a.Power-50)*0.84 + float64(a.Dex-50)*0.16)
			if int32(s.itemRoll(1, 10000)) <= n && f[9] < f[10] {
				f[9]++
			}
		}
		var packet string
		amount, gain, packet, valid = s.workGain(v, w, rank, 1)
		if !valid {
			return "", false
		}
		out += packet
		if gain.LevelChanged {
			levelUp = 1
		}
		image, name = f[1], item.Text[0]
		if f[63] != 0 {
			name = item.Text[1]
			for slot, other := range l.Items {
				if slot < 8 || other == nil || other.Fields[0] != id || other.Fields[63] == 0 {
					continue
				}
				n := min(f[9], other.Fields[10]-other.Fields[9])
				if n > 0 {
					other.Fields[9] += n
					f[9] -= n
					out += w.view.slots(v.inventoryPage, slot)
				}
				if f[9] == 0 {
					break
				}
			}
		}
		if f[9] > 0 {
			l.Items[dest] = item
			out += w.view.slots(v.inventoryPage, dest)
		}
	}
	packet, injury := s.workInjury(v, w, false)
	if injury < 0 {
		return "", false
	}
	out += packet
	activity := a.WorkFame(w.def, 0, w.level, s.cfg.primary.Integer("maxfame", 200999), id >= 0, true, false)
	if a.JobAncestry == w.def.Fields[16] {
		titles, ok := s.itemTitles(l)
		if !ok {
			return "", false
		}
		out += titles
	}
	if a.ForcePoint == cost {
		for slot, item := range l.Items {
			if slot >= 8 && item != nil && item.Fields[63] != 0 && item.Fields[45] == 18 && item.Fields[46] != 0 {
				a.ForcePoint = min(l.Status.Values[1], a.ForcePoint+item.Fields[46])
				l.ConsumeItem(slot)
				out += w.view.slots(v.inventoryPage, slot)
				break
			}
		}
	}
	a.ForcePoint -= cost
	out += workStatus(l, gain, false)
	return out + w.result(id >= 0, fmt.Sprintf("%d|%d|%d|0|0|0|%d|%s|%d", amount, activity, levelUp, image, prepared(name, 127), assisted)), true
}
