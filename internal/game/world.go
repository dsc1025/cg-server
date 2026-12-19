package game

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
)

type Actor struct {
	Session session.ID
	Key     character.Key
}
type OwnedPet struct {
	Owner Handle[Actor]
	Bank  bool
	Slot  int
	Pet   *character.Pet
}
type OwnedItem struct {
	Owner Handle[Actor]
	Pet   Handle[OwnedPet]
	Bank  bool
	Slot  int
	Item  *character.Item
}
type World struct {
	houseSaves                     map[int32]*HouseSave
	GuildGuardians                 map[int32]*[3]GuildGuardian
	battles                        *Slots[BattleRuntime]
	battleCursor                   int
	ground                         map[Handle[Object]]*groundAsset
	profiles                       map[int32]*Presence
	profileCursor, profileCapacity int32
	Objects                        *Objects
	players                        *Slots[Actor]
	pets                           *Slots[OwnedPet]
	items                          *Slots[OwnedItem]
	npcs                           *Slots[NPC]
	npcSpawns                      []npcSpawn
	npcCursor                      int
	byKey                          map[character.Key]*Presence
	bySession                      map[session.ID]*Presence
}
type Presence struct {
	profile   int32
	Actor     Handle[Actor]
	Object    Handle[Object]
	Pets      []Handle[OwnedPet]
	Items     []Handle[OwnedItem]
	FieldPets [5]Handle[Object]
}

func NewWorld(d *resource.Data, c Capacity) (*World, error) {
	layout, err := c.Layout()
	if err != nil {
		return nil, err
	}
	if d == nil {
		return nil, errors.New("missing world maps")
	}
	players, _ := NewSlots[Actor](layout.Players.Base, layout.Players.Count)
	battles, _ := NewSlots[BattleRuntime](layout.Battles.Base, layout.Battles.Count)
	pets, _ := NewSlots[OwnedPet](layout.Pets.Base, layout.Pets.Count)
	items, _ := NewSlots[OwnedItem](1, layout.Items.Count-1)
	npcs, _ := NewSlots[NPC](layout.NPCs.Base, layout.NPCs.Count)
	return &World{Objects: newObjects(d, c.Objects), battles: battles, players: players, pets: pets, items: items, npcs: npcs, byKey: make(map[character.Key]*Presence), bySession: make(map[session.ID]*Presence), profiles: make(map[int32]*Presence), profileCapacity: int32(layout.NPCs.Base + layout.NPCs.Count)}, nil
}
func (w *World) Enter(id session.ID, k character.Key, l *character.Login) (*Presence, bool) {
	if l == nil || k.Account == "" || string(k.Account) != l.State.CDKey || k.Registration != l.State.Registration || w.byKey[k] != nil || w.bySession[id] != nil {
		return nil, false
	}
	h, ok := w.players.Acquire(Actor{id, k})
	if !ok {
		return nil, false
	}
	p := &Presence{Actor: h, profile: -1}
	w.byKey[k], w.bySession[id] = p, p
	success := false
	defer func() {
		if !success {
			w.Leave(p)
		}
	}()
	item := func(i *character.Item, slot int, bank bool, pet Handle[OwnedPet]) bool {
		if i == nil {
			return true
		}
		v, ok := w.items.Acquire(OwnedItem{h, pet, bank, slot, i})
		if ok {
			p.Items = append(p.Items, v)
		}
		return ok
	}
	pets := func(list map[int]*character.Pet, count int, bank bool) bool {
		seen := 0
		for i := 0; i < count; i++ {
			pet := list[i]
			if pet == nil {
				continue
			}
			v, ok := w.pets.Acquire(OwnedPet{h, bank, i, pet})
			if !ok {
				return false
			}
			p.Pets = append(p.Pets, v)
			seen++
			for slot, e := range pet.Equipment {
				if !item(e, slot, bank, v) {
					return false
				}
			}
		}
		return seen == len(list)
	}
	for i, v := range l.Items {
		if !item(v, i, false, Handle[OwnedPet]{}) {
			return nil, false
		}
	}
	if !pets(l.Pets, 5, false) {
		return nil, false
	}
	a := &l.State
	p.Object, ok = w.Objects.Add(Object{[12]int32{1, int32(h.Number()), a.MapID, a.X, a.Y, a.Floor}})
	if !ok {
		return nil, false
	}
	seen := 0
	for i := 0; i < int(a.MaxPoolItemHaveLimit); i++ {
		if v := l.Bank[i]; v != nil {
			if !item(v, i, true, Handle[OwnedPet]{}) {
				return nil, false
			}
			seen++
		}
	}
	if seen != len(l.Bank) || !pets(l.BankPets, int(a.MaxPoolPetHaveLimit), true) {
		return nil, false
	}
	success = true
	return p, true
}
func (w *World) Leave(p *Presence) bool {
	if p == nil {
		return false
	}
	a, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[a.Key] != p || w.bySession[a.Session] != p {
		return false
	}
	if w.profiles[p.profile] == p {
		delete(w.profiles, p.profile)
	}
	delete(w.byKey, a.Key)
	delete(w.bySession, a.Session)
	w.Objects.Remove(p.Object)
	for _, h := range p.FieldPets {
		if h != (Handle[Object]{}) {
			w.Objects.Remove(h)
		}
	}
	for _, h := range p.Items {
		w.items.Release(h)
	}
	for _, h := range p.Pets {
		w.pets.Release(h)
	}
	return w.players.Release(p.Actor)
}
func (w *World) PresenceByKey(key character.Key) *Presence { return w.byKey[key] }

func (w *World) EachPlayer(visit func(Actor)) {
	for _, slot := range w.players.entries {
		if slot.value != nil {
			visit(*slot.value)
		}
	}
}

func (w *World) Player(h Handle[Actor]) (Actor, bool) {
	a, ok := w.players.Lookup(h)
	if !ok {
		return Actor{}, false
	}
	return *a, true
}
func (w *World) HasItemSpace() bool {
	return w.FreeItemSlots() > 0
}

func (w *World) FreeItemSlots() int {
	return w.items.limit - len(w.items.entries) + len(w.items.free)
}

// SampleItemID includes grants awaiting publication by EditAssets in allocation order.
func (w *World) SampleItemID(number int, pending []int32) (int32, bool) {
	pool := w.items
	if number < 0 || number >= pool.base+pool.limit {
		return 0, false
	}
	i := number - pool.base
	if i < 0 {
		return 0, true
	}
	if i < len(pool.entries) {
		if current := pool.entries[i].value; current != nil && current.Item != nil {
			return current.Item.Fields[0], true
		}
	}
	for j, id := range pending {
		next := len(pool.entries) + j
		if next >= pool.limit {
			if next-pool.limit >= len(pool.free) {
				break
			}
			next = pool.free[next-pool.limit]
		}
		if next == i {
			return id, true
		}
	}
	return 0, true
}

func (w *World) ArmorRepairFallback(itemType int32) bool {
	// The original armor check uses the item type as a runtime item number.
	i := int(itemType) - w.items.base
	if i < 0 || i >= len(w.items.entries) {
		return false
	}
	other := w.items.entries[i].value
	return other != nil && other.Item != nil && uint32(other.Item.Category()) < 5
}

func (w *World) Item(h Handle[OwnedItem]) (OwnedItem, bool) {
	v, ok := w.items.Lookup(h)
	if !ok {
		return OwnedItem{}, false
	}
	return *v, true
}
func (w *World) Pet(h Handle[OwnedPet]) (OwnedPet, bool) {
	v, ok := w.pets.Lookup(h)
	if !ok {
		return OwnedPet{}, false
	}
	return *v, true
}

func (w *World) Profile(index int32) *Presence { return w.profiles[index] }

func (w *World) ProfileIndex(p *Presence) int32 {
	if p != nil && w.profiles[p.profile] == p {
		return p.profile
	}
	return -1
}

func (w *World) RegisterProfile(p *Presence) int32 {
	if p == nil {
		return -1
	}
	if _, ok := w.players.Lookup(p.Actor); !ok {
		return -1
	}
	if w.profiles[p.profile] == p {
		return p.profile
	}
	for range w.profileCapacity {
		slot := w.profileCursor
		w.profileCursor = (slot + 1) % w.profileCapacity
		if w.profiles[slot] == nil {
			w.profiles[slot] = p
			p.profile = slot
			return slot
		}
	}
	return -1
}
