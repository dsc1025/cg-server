package character

import "slices"

type TradeOffer struct {
	Items []int
	Pets  []int
	Gold  int32
}

type TradeSide struct {
	Login         *Login
	Offer         TradeOffer
	Page          int
	Eat           [5]int32
	Items         []int
	Pets          []int
	Display       int
	LevelRejected *Pet
}

func (l *Login) TradeItem(slot int) bool {
	if slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[slot] == nil {
		return false
	}
	f := &l.Items[slot].Fields
	return f[52] == 0 && f[53] == 0 && f[54] != 0
}

func ExchangeTrade(a, b *TradeSide, limit int32) bool {
	a.LevelRejected, b.LevelRejected = nil, nil
	if a.Login == nil || b.Login == nil || a.Login == b.Login || limit < 0 {
		return false
	}
	sides := [2]*TradeSide{a, b}
	var items [2][]*Item
	var pets [2][]*Pet
	var times [2][]int32
	var gold [2]int32
	for i, side := range sides {
		l := side.Login
		n := min(len(l.Items), int(l.State.ItemLimit))
		if len(side.Offer.Items) > 20 || side.Page < 0 || side.Page > n/20 {
			return false
		}
		free := 0
		for slot := 8; slot < n; slot++ {
			if l.Items[slot] == nil {
				free++
			}
		}
		for j, slot := range side.Offer.Items {
			if !l.TradeItem(slot) || slices.Contains(side.Offer.Items[:j], slot) {
				return false
			}
			items[i] = append(items[i], l.Items[slot])
		}
		if free+len(items[i]) < len(sides[1-i].Offer.Items) {
			return false
		}
	}
	for i, side := range sides {
		l, other := side.Login, sides[1-i]
		if len(side.Offer.Pets) > 5 {
			return false
		}
		for j, slot := range side.Offer.Pets {
			pet := l.Pets[slot]
			if slot < 0 || slot >= 5 || pet == nil || pet.Fields[56] != 0 || slices.Contains(side.Offer.Pets[:j], slot) {
				return false
			}
			if pet.Fields[8]-other.Login.State.Level > 5 {
				side.LevelRejected = pet
				return false
			}
			pets[i] = append(pets[i], pet)
			times[i] = append(times[i], side.Eat[slot])
		}
	}
	for i, side := range sides {
		if side.Login.Pets == nil && len(pets[1-i]) > 0 || len(side.Login.Pets)-len(pets[i])+len(pets[1-i]) > 5 {
			return false
		}
	}
	for i, side := range sides {
		value := int64(side.Login.State.Gold) - int64(side.Offer.Gold) + int64(sides[1-i].Offer.Gold)
		if side.Offer.Gold < 0 || side.Offer.Gold > side.Login.State.Gold || value > int64(limit)*10000 || value > 1<<31-1 {
			return false
		}
		gold[i] = int32(value)
	}
	for _, side := range sides {
		side.Items = slices.Clone(side.Offer.Items)
		for _, slot := range side.Items {
			side.Login.Items[slot] = nil
		}
	}
	for i, side := range sides {
		l := side.Login
		n := min(len(l.Items), int(l.State.ItemLimit))
		start := 8 + side.Page*20
		for _, item := range items[1-i] {
			slot := start
			for slot < n && l.Items[slot] != nil {
				slot++
			}
			if slot >= n {
				slot = 8
				for slot < n && l.Items[slot] != nil {
					slot++
				}
			}
			if slot >= n {
				return false
			}
			l.Items[slot] = item
			if !slices.Contains(side.Items, slot) {
				side.Items = append(side.Items, slot)
			}
		}
	}
	for _, side := range sides {
		side.Pets = slices.Clone(side.Offer.Pets)
		for _, slot := range side.Pets {
			delete(side.Login.Pets, slot)
			side.Eat[slot] = 0
			if side.Login.State.DefaultPet == int32(slot) {
				side.Login.State.DefaultPet = -1
			}
			if side.Display == slot {
				side.Display = -1
			}
		}
	}
	for i, side := range sides {
		for j, pet := range pets[1-i] {
			slot := 0
			for slot < 5 && side.Login.Pets[slot] != nil {
				slot++
			}
			if slot >= 5 {
				return false
			}
			pet.Fields[70] = 0
			if pet.Text[2] != "" {
				pet.Text[2] = side.Login.State.CDKey
			}
			side.Login.Pets[slot], side.Eat[slot] = pet, times[1-i][j]
			if !slices.Contains(side.Pets, slot) {
				side.Pets = append(side.Pets, slot)
			}
		}
	}
	a.Login.State.Gold, b.Login.State.Gold = gold[0], gold[1]
	return true
}
