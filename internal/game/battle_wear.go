package game

import (
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

type WearRules struct {
	configured     bool
	chance, change [4]int32
}

func (r *WearRules) Values() (chance, change [4]int32) {
	if r == nil || !r.configured {
		return [4]int32{20000, 10000, 100, 1}, [4]int32{-1, -2, 10, 50}
	}
	return r.chance, r.change
}

func (r *WearRules) Configure(chances bool, values [4]int32) bool {
	chance, change := r.Values()
	if chances {
		var total int32
		for _, n := range values {
			if n < 0 || n > 100000 {
				return false
			}
			total += n
		}
		if total > 100000 {
			return false
		}
		chance = values
	} else {
		if values[2] < 0 || values[2] > 100 || values[3] < 0 || values[3] > 100 {
			return false
		}
		change = values
		for i := 0; i < 2; i++ {
			if change[i] > 0 {
				change[i] = -change[i]
			}
		}
	}
	*r = WearRules{configured: true, chance: chance, change: change}
	return true
}

func (b *BattleRuntime) wearItem(item *character.Item) (int, bool) {
	if item == nil || !item.Enabled || item.Fields[4]&0x10 != 0 {
		return 0, true
	}
	draw, ok := b.draw(0, 99999)
	if !ok {
		return 0, false
	}
	f := &item.Fields
	current := f[65]
	f[71] = current
	reason := 0
	chance, change := b.notices.Wear.Values()
	super := chance[3]
	hard := super + chance[2]
	normal := hard + chance[1]
	switch {
	case draw < super:
		reason = 1
		current -= max(1, damageInt(float64(change[3])*0.01*float64(current)))
	case draw < hard:
		reason = 2
		current -= max(1, damageInt(float64(change[2])*0.01*float64(f[13])))
	case draw < normal:
		current += change[1]
	case draw < normal+chance[0]:
		current += change[0]
	}
	f[65] = max(0, current)
	return reason, true
}

func wearName(item *character.Item) string {
	if item.Fields[4]&1 != 0 && item.Text[2] != "" {
		return item.Text[2]
	}
	if item.Fields[63] != 0 {
		return item.Text[1]
	}
	return item.Text[0]
}

func (b *BattleRuntime) wearEquipment(name string, items []*character.Item) bool {
	messages := b.notices.Messages
	var hints strings.Builder
	for _, item := range items {
		reason, ok := b.wearItem(item)
		if !ok {
			return false
		}
		if reason != 1 {
			continue
		}
		if hints.Len() == 0 {
			hints.WriteString("CHT|14|4|3|0|")
			hints.WriteString(strings.Replace(messages[660], "%s", name[:min(32, len(name))], 1))
		} else {
			hints.WriteString(messages[659])
		}
		hints.WriteString(strings.Replace(messages[661], "%s", wearName(item), 1))
	}
	if hints.Len() == 0 {
		return true
	}
	hints.WriteString(messages[742])
	return b.Deferred.Append(hints.String())
}

func (b *BattleRuntime) wearHit(pos int) bool {
	e, a := b.actorAt(pos)
	if a == nil {
		return false
	}
	owner := a.Player
	if a.Pet != nil {
		rider := b.Entry(a.Owner)
		if rider == nil || rider.Actor.Player == nil {
			return false
		}
		owner = rider.Actor.Player
	}
	if owner == nil || b.notices.WearFloors.Exempt(int(owner.State.Floor)) {
		return true
	}
	if p := a.Pet; p != nil {
		if !b.wearEquipment(p.Text[0], p.Equipment[:]) {
			return false
		}
		if e.Actor.Mount != a {
			return true
		}
	}
	return b.wearEquipment(owner.State.Name, owner.Items[:min(8, len(owner.Items))])
}
