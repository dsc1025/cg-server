package game

import "github.com/dsc1025/cg-server/internal/random"

type battleLoot struct {
	pool        []Handle[OwnedItem]
	assigned    [5][3]Handle[OwnedItem]
	distributed bool
}

func releaseDrop(h Handle[OwnedItem]) {
	if h.pool == nil {
		return
	}
	if item, ok := h.pool.Lookup(h); ok && item.Owner.pool == nil && item.Pet.pool == nil && !item.Bank {
		h.pool.Release(h)
	}
}

func (l *battleLoot) discard(slot int) {
	for _, h := range l.assigned[slot] {
		releaseDrop(h)
	}
	clear(l.assigned[slot][:])
}

func (b *BattleRuntime) releaseLoot() {
	if b.loot == nil {
		return
	}
	for _, h := range b.loot.pool {
		releaseDrop(h)
	}
	for slot := range b.loot.assigned {
		b.loot.discard(slot)
	}
	b.loot = nil
}

func (b *BattleRuntime) collectLoot(spawn *BattleSpawn, direct bool) bool {
	if spawn == nil || !direct && b.AccountingMode == 1 {
		return true
	}
	for i := 23; i < 28; i++ {
		releaseDrop(spawn.Items[i])
		spawn.Items[i] = Handle[OwnedItem]{}
	}
	for i := 8; i < 23; i++ {
		h := spawn.Items[i]
		if h.pool == nil {
			continue
		}
		owned, ok := h.pool.Lookup(h)
		if !ok || owned.Owner.pool != nil || owned.Pet.pool != nil || owned.Bank {
			continue
		}
		if b.loot == nil {
			b.loot = &battleLoot{pool: make([]Handle[OwnedItem], 0, 15)}
		}
		if direct {
			slots := [5]int{}
			n := 0
			for j := range slots {
				a := &b.Roster[0][j].Actor
				if a.Player != nil && a.Player.State.DataFlags1&1 == 0 {
					slots[n] = j
					n++
				}
			}
			if n == 0 {
				continue
			}
			index, valid := b.draw(0, int32(n-1))
			if !valid {
				return false
			}
			slot := slots[index]
			items := &b.loot.assigned[slot]
			if !b.placeDrop(items[:], h) {
				return false
			}
			for j, item := range items {
				if item.pool != nil {
					b.Roster[0][slot].Fields[73+j] = int32(item.Number())
				}
			}
		} else if len(b.loot.pool) < 15 {
			b.loot.pool = append(b.loot.pool, h)
		} else if !b.placeDrop(b.loot.pool, h) {
			return false
		}
		spawn.Items[i] = Handle[OwnedItem]{}
	}
	return true
}

func (b *BattleRuntime) placeDrop(items []Handle[OwnedItem], h Handle[OwnedItem]) bool {
	for i, item := range items {
		if item.pool == nil {
			items[i] = h
			return true
		}
	}
	replace, ok := b.draw(0, 1)
	if !ok {
		return false
	}
	if replace == 0 {
		releaseDrop(h)
		return true
	}
	i, ok := b.draw(0, int32(len(items)-1))
	if !ok {
		return false
	}
	releaseDrop(items[i])
	items[i] = h
	return true
}

func shuffleDrops(items []Handle[OwnedItem], created int32) {
	if len(items) < 2 {
		return
	}
	seed := max(1, uint32(created)%2147483647)
	stream := random.New(seed - 1)
	i := 1
	if len(items)%2 == 0 {
		j := stream.Battle.Between(0, 1)
		items[1], items[j] = items[j], items[1]
		i++
	}
	for ; i < len(items); i += 2 {
		span := int32(i + 2)
		draw := stream.Battle.Between(0, (span-1)*span-1)
		j, k := draw/span, draw%span
		items[i], items[j] = items[j], items[i]
		items[i+1], items[k] = items[k], items[i+1]
	}
}

func (b *BattleRuntime) distributeLoot() bool {
	l := b.loot
	if l == nil || l.distributed || len(l.pool) == 0 {
		return true
	}
	if b.rewards == nil {
		return false
	}
	if b.rewards.eligible == 0 {
		return true
	}
	var capacity [15]int
	var candidates []int
	for i := range l.assigned {
		a := &b.Roster[0][i].Actor
		if a.Player == nil || a.Player.State.DataFlags1&1 != 0 {
			continue
		}
		limit := min(28, int(a.Player.State.ItemLimit))
		if limit > len(a.Player.Items) {
			return false
		}
		for j := 8; j < limit; j++ {
			if a.Player.Items[j] == nil {
				capacity[i]++
			}
		}
		if capacity[i] > 0 {
			candidates = append(candidates, i)
		}
	}
	pool := append([]Handle[OwnedItem](nil), l.pool...)
	if len(pool) > 3*len(candidates) {
		shuffleDrops(pool, b.Created)
	}
	var assigned [5][3]Handle[OwnedItem]
	var counts [5]int
	for i, h := range pool {
		if len(candidates) == 0 {
			break
		}
		n, ok := b.draw(0, int32(len(candidates)-1))
		if !ok {
			return false
		}
		slot := candidates[n]
		assigned[slot][counts[slot]] = h
		counts[slot]++
		pool[i] = Handle[OwnedItem]{}
		// Native distribution indexes capacity by drop order, even when the selected slot differs.
		capacity[i]--
		if counts[slot] >= 3 || capacity[i] < 1 {
			candidates = append(candidates[:n], candidates[n+1:]...)
		}
	}
	for i, items := range assigned {
		for j, h := range items {
			if h.pool == nil {
				continue
			}
			releaseDrop(l.assigned[i][j])
			l.assigned[i][j] = h
			b.Roster[0][i].Fields[73+j] = int32(h.Number())
		}
	}
	l.pool = pool
	l.distributed = true
	return true
}
