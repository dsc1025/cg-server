package character

type BankSlot struct {
	Bank bool
	Slot int
}

type BankChanges struct {
	Items, Pets []BankSlot
	Gold        []int32
}

func (a *State) BankGold(deposit bool, amount, carriedLimit, bankLimit int32) bool {
	src, dst, limit := &a.PoolGold, &a.Gold, carriedLimit
	if deposit {
		src, dst, limit = dst, src, bankLimit
	}
	if a.WhichType != 1 || amount < 1 || *src < amount || int64(*dst)+int64(amount) > int64(limit)*10000 || int64(*dst)+int64(amount) > 1<<31-1 {
		return false
	}
	*src -= amount
	*dst += amount
	return true
}

func (l *Login) bankItem(pos BankSlot) (*Item, bool) {
	if pos.Bank {
		return l.Bank[pos.Slot], pos.Slot >= 0 && pos.Slot < int(l.State.MaxPoolItemHaveLimit)
	}
	if pos.Slot < 8 || pos.Slot >= min(len(l.Items), int(l.State.ItemLimit)) {
		return nil, false
	}
	return l.Items[pos.Slot], true
}

func (l *Login) putItem(pos BankSlot, item *Item) {
	if !pos.Bank {
		l.Items[pos.Slot] = item
	} else if item == nil {
		delete(l.Bank, pos.Slot)
	} else {
		l.Bank[pos.Slot] = item
	}
}

func (l *Login) BankItem(from, to BankSlot, quantity int32) bool {
	if from == to || !from.Bank && !to.Bank || l.State.Gold < 0 || l.Bank == nil {
		return false
	}
	src, ok := l.bankItem(from)
	if !ok || src == nil || !from.Bank && (src.Fields[52] != 0 || src.Fields[53] != 0) {
		return false
	}
	dst, ok := l.bankItem(to)
	if !ok || dst == src || !to.Bank && dst != nil && (dst.Fields[52] != 0 || dst.Fields[53] != 0) {
		return false
	}
	src, dst, _ = transferStack(src, dst, quantity)
	l.putItem(from, src)
	l.putItem(to, dst)
	return true
}

func (l *Login) petStorage(pos BankSlot) (map[int]*Pet, bool) {
	if pos.Bank {
		return l.BankPets, l.BankPets != nil && pos.Slot >= 0 && pos.Slot < int(l.State.MaxPoolPetHaveLimit)
	}
	return l.Pets, l.Pets != nil && pos.Slot >= 0 && pos.Slot < 5
}

func (l *Login) BankPet(from, to BankSlot) bool {
	if from == to || !from.Bank && !to.Bank || l.State.Gold < 0 {
		return false
	}
	src, ok := l.petStorage(from)
	if !ok || src[from.Slot] == nil {
		return false
	}
	dst, ok := l.petStorage(to)
	if !ok {
		return false
	}
	a, b := src[from.Slot], dst[to.Slot]
	if a.Fields[56] != 0 || b != nil && b.Fields[56] != 0 {
		return false
	}
	for _, pos := range [...]BankSlot{from, to} {
		if !pos.Bank {
			if l.State.DefaultPet == int32(pos.Slot) {
				l.State.DefaultPet = -1
			}
			if pet := l.Pets[pos.Slot]; pet != nil {
				pet.Fields[70] = 0
			}
		}
	}
	delete(src, from.Slot)
	dst[to.Slot] = a
	if b != nil {
		src[from.Slot] = b
	}
	return true
}

func bankSelected(mask int32, slot int) bool {
	return uint32(mask)&(1<<min(slot, 31)) != 0
}

func (l *Login) BankBatch(req [6]int32, page int, carriedLimit, bankLimit int32) (BankChanges, bool) {
	var changes BankChanges
	a := &l.State
	if req[4] < 0 || req[5] < 0 || req[4] > a.PoolGold || req[5] > a.Gold ||
		int64(a.Gold)+int64(req[4]) > int64(carriedLimit)*10000 || int64(a.PoolGold)+int64(req[5]) > int64(bankLimit)*10000 {
		return changes, false
	}
	total := 0
	for i := range 100 {
		if l.Bank[i] != nil {
			total++
		}
		if bankSelected(req[1], i) {
			total++
			item, ok := l.bankItem(BankSlot{Slot: i + 8})
			if !ok || item == nil || item.Fields[52] != 0 || item.Fields[53] != 0 {
				return changes, false
			}
		}
	}
	if total > 100 {
		return changes, false
	}
	for i := range 5 {
		if bankSelected(req[3], i) && l.Pets[i] == nil {
			return changes, false
		}
	}
	for i := range 100 {
		if bankSelected(req[0], i) {
			to := BankSlot{Slot: l.emptyBag(page)}
			if !l.BankItem(BankSlot{true, i}, to, -1) {
				return changes, false
			}
			changes.Items = append(changes.Items, to)
		}
	}
	for i := range 100 {
		if bankSelected(req[1], i) {
			dest := 0
			for dest < 100 && l.Bank[dest] != nil {
				dest++
			}
			from := BankSlot{Slot: i + 8}
			if dest == 100 || !l.BankItem(from, BankSlot{true, dest}, -1) {
				return changes, false
			}
			changes.Items = append(changes.Items, from)
		}
	}
	var withdrawals, deposits []*Pet
	for group, list := range []map[int]*Pet{l.BankPets, l.Pets} {
		limit := int(a.MaxPoolPetHaveLimit)
		if group == 1 {
			limit = 5
		}
		for i := range limit {
			pet := list[i]
			if pet == nil || !bankSelected(req[2+group], i) {
				continue
			}
			if pet.Fields[56] != 0 {
				return changes, false
			}
			delete(list, i)
			if group == 0 {
				withdrawals = append(withdrawals, pet)
			} else {
				deposits = append(deposits, pet)
				changes.Pets = append(changes.Pets, BankSlot{Slot: i})
				pet.Fields[70] = 0
				if a.DefaultPet == int32(i) {
					a.DefaultPet = -1
				}
			}
		}
	}
	if len(l.Pets)+len(withdrawals) > 5 || len(l.BankPets)+len(deposits) > int(a.MaxPoolPetHaveLimit) {
		return changes, false
	}
	for group, pets := range [][]*Pet{withdrawals, deposits} {
		list := l.Pets
		if group == 1 {
			list = l.BankPets
		}
		for _, pet := range pets {
			i := 0
			for list[i] != nil {
				i++
			}
			list[i] = pet
			if group == 0 {
				changes.Pets = append(changes.Pets, BankSlot{Slot: i})
			}
		}
	}
	for i, amount := range req[4:] {
		if amount > 0 {
			if !a.BankGold(i == 1, amount, carriedLimit, bankLimit) {
				return changes, false
			}
			changes.Gold = append(changes.Gold, a.Gold)
		}
	}
	changes.Gold = append(changes.Gold, a.Gold)
	return changes, true
}
