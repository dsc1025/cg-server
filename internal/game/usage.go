package game

type PoolUsage struct {
	Used, Capacity int
}

type WorldUsage struct {
	Objects, Players, Items, Pets, NPCs PoolUsage
}

func (s *Slots[T]) usage() PoolUsage {
	return PoolUsage{len(s.entries) - len(s.free), s.limit}
}

func (w *World) Usage() WorldUsage {
	return WorldUsage{
		Objects: PoolUsage{w.Objects.used, w.Objects.slots.limit},
		Players: w.players.usage(),
		Items:   w.items.usage(),
		Pets:    w.pets.usage(),
		NPCs:    w.npcs.usage(),
	}
}
