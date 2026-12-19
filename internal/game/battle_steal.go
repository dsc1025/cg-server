package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func (w *World) TakeBattleItem(p *Presence, l *character.Login, slot int, spawn *BattleSpawn, index int) bool {
	if spawn == nil || uint(index) >= uint(len(spawn.Items)) || !w.takeUnownedItem(p, l, slot, spawn.Items[index], index) {
		return false
	}
	spawn.Items[index] = Handle[OwnedItem]{}
	return true
}

func (w *World) takeUnownedItem(p *Presence, l *character.Login, slot int, h Handle[OwnedItem], index int) bool {
	if p == nil || l == nil || slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[slot] != nil {
		return false
	}
	actor, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != l.State.Registration || string(actor.Key.Account) != l.State.CDKey {
		return false
	}
	owned, ok := w.items.Lookup(h)
	if !ok || owned.Item == nil || owned.Owner.pool != nil || owned.Pet.pool != nil || owned.Bank || owned.Slot != index {
		return false
	}
	owned.Owner, owned.Slot = p.Actor, slot
	l.Items[slot] = owned.Item
	p.Items = append(p.Items, h)
	return true
}

func stealRate(grade, level int32, bonus bool) int32 {
	if level < 1 {
		return 0
	}
	if level > grade {
		if !bonus {
			return 0
		}
		return max(1, 14/(level-grade)/(max(2, level)-1))
	}
	rate := 48 + (grade-level)*8
	if bonus {
		rate += 8
	}
	return min(96, rate)
}

func (t battleTargets) lootSlot(a *BattleActor) int {
	page := 0
	if t.notices.InventoryPage != nil {
		page = t.notices.InventoryPage(a.Number)
	}
	if page < 0 || page > (1<<31-9)/20 {
		return -2
	}
	limit := min(len(a.Player.Items), int(a.Player.State.ItemLimit))
	for _, start := range []int{8 + page*20, 8} {
		for i := start; i < limit; i++ {
			if a.Player.Items[i] == nil {
				return i
			}
		}
	}
	return -1
}

func (t battleTargets) attemptSteal(a, d *BattleActor, grade int32) (bool, bool) {
	name := d.Enemy.Name
	name = name[:min(32, len(name))]
	if d.Spawn == nil || d.Spawn.Items[23].pool == nil {
		return false, t.theftChat(749, name)
	}
	h := d.Spawn.Items[23]
	owned, ok := h.pool.Lookup(h)
	if !ok || owned.Item == nil {
		return false, t.theftChat(749, name)
	}
	if owned.Owner.pool != nil {
		return false, true
	}
	slot := t.lootSlot(a)
	if slot == -2 {
		return false, false
	}
	if slot < 0 {
		return false, t.theftChat(750)
	}
	item := owned.Item
	rate := stealRate(grade, item.Fields[11], theftEquipment(a))
	draw, ok := t.draw(0, 99)
	if !ok {
		return false, false
	}
	source := a.Player.State.Name
	source = source[:min(32, len(source))]
	if draw >= rate {
		return false, t.theftChat(747, source, name, item.Fields[11])
	}
	if t.notices.ReceiveLoot == nil || !t.notices.ReceiveLoot(a.Number, slot, d.Spawn, 23) {
		return false, false
	}
	display := item.Text[0]
	if item.Fields[63] != 0 {
		display = item.Text[1]
	}
	return true, t.theftChat(746, source, name, display)
}

func (t battleTargets) steal(pos, target int, a, d *BattleActor, grade int32, options string, rules BattleRules) bool {
	success, ok := t.attemptSteal(a, d, grade)
	if !ok {
		return false
	}
	if paid, ok := t.paySkill(pos); !paid || !ok {
		return false
	}
	flags := a.equipmentFlags() & 1
	if success {
		t.targetFame(a, target, 120, 15, false)
		flags |= 0x80000
	}
	if _, raw, found := strings.Cut(options, "MD:"); found {
		var mode int
		if _, err := fmt.Sscanf(raw, "%d", &mode); err == nil && mode == 1 {
			flags |= 1
		}
	}
	if !t.Output.Append(fmt.Sprintf("d%X|f%X|A|", target, flags)) {
		return false
	}
	if flags&1 != 0 {
		rate, ok := t.strikeOption(a, "DD:", 0)
		if !ok {
			return false
		}
		rules.MaxCounter = 10
		s := strikeContext{battleTargets: t, rules: rules, factor: float32(float64(rate)/100 + 1), secondary: t.AtPosition(pos).secondaryFactor()}
		code, ok := s.attackOnce(pos, target, 6, false)
		if !ok {
			return false
		}
		if code != 2 {
			if _, ok = s.counters(target, pos); !ok {
				return false
			}
		}
	} else if !success && !t.theftCounter(target, pos, rules) {
		return false
	}
	return t.Output.Append("FF|")
}
