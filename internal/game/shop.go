package game

import "github.com/dsc1025/cg-server/internal/character"

func (w *World) TakeProduct(n *NPC, index int, quantity int32, p *Presence, l *character.Login, slot int, now int32, factory NPCFactory) bool {
	item := w.Product(n, index)
	if item == nil || p == nil || l == nil || slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) ||
		l.Items[slot] != nil || quantity < 1 || quantity > max(1, item.Fields[10]) {
		return false
	}
	actor, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != l.State.Registration || string(actor.Key.Account) != l.State.CDKey {
		return false
	}
	h := n.Stock[index]
	entry, _ := w.items.Lookup(h)
	item.Fields[9] = quantity
	entry.Owner, entry.Slot = p.Actor, slot
	p.Items = append(p.Items, h)
	l.Items[slot] = item
	n.Stock[index] = Handle[OwnedItem]{}
	if w.HasItemSpace() {
		replacement := character.NewItem(item.Fields[0], now, w.Objects.data, factory.Config, factory.Roll)
		if replacement != nil {
			replacement.Fields[9], replacement.Fields[63] = 1, 1
			n.Stock[index], _ = w.items.Acquire(OwnedItem{Item: replacement, Slot: index})
		}
	}
	return true
}
