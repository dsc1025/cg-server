package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"maps"
	"slices"
)

func (w *World) EditAssets(p *Presence, l *character.Login, edit func(*character.Login) bool) bool {
	return w.editAssets([]assetOwner{{presence: p, login: l}}, func() bool { return edit(l) })
}

func (w *World) EditPair(p *Presence, l *character.Login, other *Presence, target *character.Login, edit func(*character.Login, *character.Login) bool) bool {
	if p == other || l == target {
		return false
	}
	owners := []assetOwner{{presence: p, login: l}, {presence: other, login: target}}
	return w.editAssets(owners, func() bool { return edit(l, target) })
}

type assetOwner struct {
	ground    bool
	presence  *Presence
	login     *character.Login
	before    character.Login
	nextItems []Handle[OwnedItem]
	nextPets  []Handle[OwnedPet]
}

func (w *World) editAssets(owners []assetOwner, edit func() bool) bool {
	items := make(map[*character.Item]Handle[OwnedItem])
	pets := make(map[*character.Pet]Handle[OwnedPet])
	savedItems := make(map[*character.Item]character.Item)
	savedPets := make(map[*character.Pet]character.Pet)
	for idx := range owners {
		owner := &owners[idx]
		p, l := owner.presence, owner.login
		if p == nil || l == nil {
			return false
		}
		if !owner.ground {
			actor, ok := w.players.Lookup(p.Actor)
			if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != l.State.Registration || string(actor.Key.Account) != l.State.CDKey {
				return false
			}
		}
		owner.before = *l
		before := &owner.before
		before.Items = slices.Clone(l.Items)
		before.Skills = slices.Clone(l.Skills)
		for i := range before.Skills {
			before.Skills[i].Techs = slices.Clone(before.Skills[i].Techs)
		}
		before.Bank = maps.Clone(l.Bank)
		before.Pets = maps.Clone(l.Pets)
		before.BankPets = maps.Clone(l.BankPets)
		for _, h := range p.Items {
			v, ok := w.items.Lookup(h)
			if !ok || v.Owner != p.Actor || v.Item == nil {
				return false
			}
			if _, exists := items[v.Item]; exists {
				return false
			}
			items[v.Item], savedItems[v.Item] = h, *v.Item
		}
		for _, h := range p.Pets {
			v, ok := w.pets.Lookup(h)
			if !ok || v.Owner != p.Actor || v.Pet == nil {
				return false
			}
			if _, exists := pets[v.Pet]; exists {
				return false
			}
			pets[v.Pet], savedPets[v.Pet] = h, *v.Pet
		}
	}
	committed := false
	var newItems []Handle[OwnedItem]
	var newPets []Handle[OwnedPet]
	defer func() {
		if committed {
			return
		}
		for _, owner := range owners {
			*owner.login = owner.before
		}
		for item, saved := range savedItems {
			*item = saved
		}
		for pet, saved := range savedPets {
			*pet = saved
		}
		for _, h := range newItems {
			w.items.Release(h)
		}
		for _, h := range newPets {
			w.pets.Release(h)
		}
	}()
	if !edit() {
		return false
	}
	pendingItems := make(map[*character.Item]OwnedItem)
	pendingPets := make(map[*character.Pet]OwnedPet)
	type reservation struct {
		owner *assetOwner
		index int
		value OwnedItem
	}
	var waiting []reservation
	for idx := range owners {
		owner := &owners[idx]
		p, l := owner.presence, owner.login
		item := func(i *character.Item, slot int, bank bool, pet Handle[OwnedPet]) bool {
			if i == nil {
				return true
			}
			if _, exists := pendingItems[i]; exists {
				return false
			}
			next := OwnedItem{p.Actor, pet, bank, slot, i}
			h, found := items[i]
			if !found {
				var ok bool
				h, ok = w.items.Acquire(next)
				if !ok {
					waiting = append(waiting, reservation{owner, len(owner.nextItems), next})
				} else {
					newItems = append(newItems, h)
				}
			}
			owner.nextItems = append(owner.nextItems, h)
			pendingItems[i] = next
			return true
		}
		for i, v := range l.Items {
			if !item(v, i, false, Handle[OwnedPet]{}) {
				return false
			}
		}
		for _, i := range slices.Sorted(maps.Keys(l.Bank)) {
			if i < 0 || i >= int(l.State.MaxPoolItemHaveLimit) || l.Bank[i] == nil || !item(l.Bank[i], i, true, Handle[OwnedPet]{}) {
				return false
			}
		}
		for group, list := range []map[int]*character.Pet{l.Pets, l.BankPets} {
			limit := 5
			if group == 1 {
				limit = int(l.State.MaxPoolPetHaveLimit)
			}
			for _, slot := range slices.Sorted(maps.Keys(list)) {
				pet := list[slot]
				if _, exists := pendingPets[pet]; exists || pet == nil || slot < 0 || slot >= limit {
					return false
				}
				next := OwnedPet{p.Actor, group == 1, slot, pet}
				h, found := pets[pet]
				if !found {
					var ok bool
					h, ok = w.pets.Acquire(next)
					if !ok {
						return false
					}
					newPets = append(newPets, h)
				}
				pendingPets[pet] = next
				owner.nextPets = append(owner.nextPets, h)
				for i, v := range pet.Equipment {
					if !item(v, i, group == 1, h) {
						return false
					}
				}
			}
		}
	}
	if len(waiting) != 0 {
		available := 0
		for item := range items {
			if _, retained := pendingItems[item]; !retained {
				available++
			}
		}
		if available < len(waiting) {
			return false
		}
	}
	for _, owner := range owners {
		p := owner.presence
		for _, h := range p.Items {
			v, _ := w.items.Lookup(h)
			if next, found := pendingItems[v.Item]; found {
				*v = next
			} else {
				w.items.Release(h)
			}
		}
		for _, h := range p.Pets {
			v, _ := w.pets.Lookup(h)
			if next, found := pendingPets[v.Pet]; found {
				*v = next
			} else {
				w.pets.Release(h)
			}
		}
		p.Items, p.Pets = owner.nextItems, owner.nextPets
	}
	for _, r := range waiting {
		r.owner.nextItems[r.index], _ = w.items.Acquire(r.value)
	}
	committed = true
	return true
}
