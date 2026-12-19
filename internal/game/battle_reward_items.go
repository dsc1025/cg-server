package game

type rewardItem struct {
	slot  int
	image int32
	name  string
}

func (w *World) grantItems(b *BattleRuntime, slot int, p *Presence) bool {
	if b.loot == nil {
		return true
	}
	e := &b.Roster[0][slot]
	r := &b.rewards.owners[slot]
	l := e.Actor.Player
	if l == nil || r.login != l || l.State.DataFlags1&1 != 0 {
		return true
	}
	limit := min(28, int(l.State.ItemLimit))
	if limit > len(l.Items) {
		return false
	}
	for i, h := range b.loot.assigned[slot] {
		if h.pool == nil {
			continue
		}
		owned, ok := w.items.Lookup(h)
		if !ok || owned.Item == nil || owned.Owner.pool != nil || owned.Pet.pool != nil || owned.Bank {
			return false
		}
		dest := 8
		for dest < limit && l.Items[dest] != nil {
			dest++
		}
		if dest >= limit {
			releaseDrop(h)
		} else {
			if !w.takeUnownedItem(p, l, dest, h, owned.Slot) {
				return false
			}
			item := owned.Item
			index := 0
			if item.Fields[63] != 0 {
				index = 1
			}
			r.items[i] = rewardItem{dest, item.DisplayImage(), item.Text[index]}
		}
		e.Fields[73+i] = -1
		b.loot.assigned[slot][i] = Handle[OwnedItem]{}
	}
	return true
}
