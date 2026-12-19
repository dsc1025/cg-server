package resource

import (
	"context"
	"errors"
	"sync"

	"github.com/dsc1025/cg-server/internal/random"
)

var ErrDungeonStale = errors.New("dungeon generation no longer matches the live world")

// The game loop owns reservations and publication. Generators share only
// immutable resource tables and copy the templates needed by each job.
type DungeonWorkers struct {
	builds         sync.WaitGroup
	ClaimsDisabled bool
	NewRandom      func() *random.Dungeon
	Spawn          func([]DungeonKey, int32) bool
	Queue          *DungeonQueue
	Slots          *DungeonSlots
	sequence       int32
	pending        [2]*DungeonBuild
}

type DungeonBuild struct {
	job          *DungeonJob
	active       *ActiveDungeons
	key          DungeonKey
	config       DungeonConfig
	source       Encounter
	sourceIndex  int
	name         string
	exit         Point
	outside      map[Location]*Map
	reservations []*FloorReservation
	ctx          context.Context
	cancel       context.CancelFunc
	done         chan dungeonResult
}

type dungeonResult struct {
	floors []GeneratedFloor
	err    error
}

func (w *DungeonWorkers) Start(ctx context.Context, d *Data, worker int, name string, rng random.Dungeon, check func(Location, int, int) bool) (*DungeonBuild, error) {
	if w.ClaimsDisabled || worker < 0 || worker >= len(w.pending) || w.pending[worker] != nil {
		return nil, nil
	}
	job := w.Queue.Claim(worker)
	if job == nil {
		return nil, nil
	}
	if w.NewRandom != nil {
		rng = *w.NewRandom()
	}
	b := &DungeonBuild{job: job, active: d.Dungeons, name: name, outside: make(map[Location]*Map), done: make(chan dungeonResult, 1)}
	b.ctx, b.cancel = context.WithCancel(ctx)
	w.pending[worker] = b
	fail := func() (*DungeonBuild, error) { w.Cancel(b); return nil, ErrDungeonGeneration }
	found := false
	for _, c := range d.Dungeon.Configs {
		if c.Fields[0] == job.Config {
			b.config = c
			found = true
			break
		}
	}
	if !found || d.Dungeons == nil || !d.Dungeons.NextSequence(&w.sequence) || w.sequence == -1 {
		return fail()
	}
	b.key = DungeonKey{job.Config, w.sequence}
	if name == "" {
		name = b.config.Text[0]
		b.name = name
	}
	b.sourceIndex = d.EncounterIndex(b.config.Fields[46])
	if b.sourceIndex < 0 {
		return fail()
	}
	b.source = d.Encounters[b.sourceIndex]
	roll := func(lo, hi int) int { return int(rng.Floor.Between(int32(lo), int32(hi))) }
	plan, ok := b.config.plan(d.tiles, d.Maps, check, roll, d.Warps)
	if !ok {
		return fail()
	}
	b.exit = plan.outside(&b.config, 0)
	b.outside[b.exit.Location] = d.FindMap(b.exit.Location)
	if b.config.Fields[12] != 0 {
		loc := plan.outside(&b.config, 1).Location
		b.outside[loc] = d.FindMap(loc)
	}
	count := plan.Count
	if b.config.Fields[94] != 0 {
		count++
		if b.config.Fields[95] <= 3 {
			count++
		}
	}
	if count >= len(w.Slots.floors) {
		return fail()
	}
	ids := make([]uint32, count)
	for i := range ids {
		r := w.Slots.Reserve(b.key)
		if r == nil {
			return fail()
		}
		b.reservations = append(b.reservations, r)
		ids[i] = r.ID
	}
	local := &Data{tiles: d.tiles, Dungeon: DungeonData{Borders: d.Dungeon.Borders}}
	local.Items, local.Travel = d.Items, Travel{Bosses: d.Travel.Bosses, RandomBosses: d.Travel.RandomBosses}
	for _, index := range []int{98, 100, 102, 104, 106, 108, 110, 112, -1} {
		id := int32(770012)
		if index >= 0 {
			id = b.config.Fields[index]
		}
		if id > 0 {
			if n, ok := d.dungeonSource(id); ok {
				local.NPCs = append(local.NPCs, n)
			}
		}
	}
	w.builds.Go(func() {
		floors, err := local.buildFloors(b.ctx, b.config, plan, name, ids, b.key.Sequence, &rng)
		b.done <- dungeonResult{floors, err}
	})
	return b, nil
}

func (w *DungeonWorkers) Stop() {
	w.ClaimsDisabled = true
	for _, b := range w.pending {
		if b != nil {
			w.Cancel(b)
		}
	}
	w.builds.Wait()
}

func (d *Data) buildFloors(ctx context.Context, c DungeonConfig, p DungeonPlan, name string, ids []uint32, sequence int32, rng *random.Dungeon) ([]GeneratedFloor, error) {
	out := make([]GeneratedFloor, 0, len(ids))
	previous := p.outside(&c, 0)
	item := int32(-1)
	for i, id := range ids {
		if err := ctx.Err(); err != nil {
			return nil, err
		}
		if i < p.Count {
			f, err := d.GenerateFloor(ctx, &c, &p, name, i, id, sequence, 65535, previous, rng)
			if err != nil {
				return nil, err
			}
			if f.Special[0][0] >= 0 {
				item, _ = d.dungeonPilot(&c, &f, &rng.Shuffle)
			}
			d.ordinaryNPCs(&c, &f, &rng.Shuffle)
			if i == p.Count-1 && c.Fields[95] > 3 {
				t, ok := c.Template(func(a, b int) int { return int(rng.Floor.Between(int32(a), int32(b))) })
				if ok {
					f.selected = &t
				}
			}
			out = append(out, f)
			previous = Point{Location{1, id}, f.Stairs[2], f.Stairs[3]}
			continue
		}
		fixed, ok := p.FixedFloor(&c, name, i == len(ids)-1, int(id), previous)
		if !ok {
			return nil, ErrDungeonGeneration
		}
		m, ok := fixed.Generate(id, c.Fields[0], sequence, 65535, d.Dungeon.Borders, &rng.Shuffle)
		if !ok {
			return nil, ErrDungeonGeneration
		}
		f := GeneratedFloor{Map: m, EncounterBase: fixed.Level, EncounterStep: 1}
		if i == len(ids)-1 {
			f.conditionItem = item
		}
		if fixed.Exit != nil {
			f.Warps = []DungeonWarp{*fixed.Exit}
		}
		out = append(out, f)
	}
	return out, nil
}

func (w *DungeonWorkers) Cancel(b *DungeonBuild) bool {
	if b == nil || b.job == nil || w.pending[b.job.worker] != b {
		return false
	}
	w.pending[b.job.worker] = nil
	b.cancel()
	for _, r := range b.reservations {
		w.Slots.Cancel(r)
	}
	w.Queue.Complete(b.job)
	return true
}

// Finish never waits for generation. A canceled build has its own buffered
// completion channel, so its result cannot become the next job's result.
func (w *DungeonWorkers) Finish(d *Data, b *DungeonBuild, now int32) (bool, error) {
	if b == nil || b.job == nil || w.pending[b.job.worker] != b {
		return true, ErrDungeonStale
	}
	select {
	case result := <-b.done:
		defer w.Cancel(b)
		if err := b.ctx.Err(); err != nil {
			return true, err
		}
		if result.err != nil {
			return true, result.err
		}
		if !w.publishInstance(d, b, result.floors, now) {
			return true, ErrDungeonStale
		}
		return true, nil
	default:
		return false, nil
	}
}
