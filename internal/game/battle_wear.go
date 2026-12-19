package game

import (
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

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
	switch {
	case draw < 1:
		reason = 1
		current -= max(1, damageInt(0.5*float64(current)))
	case draw < 101:
		reason = 2
		current -= max(1, damageInt(0.1*float64(f[13])))
	case draw < 10101:
		current -= 2
	case draw < 30101:
		current--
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
