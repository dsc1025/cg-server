package resource

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/random"
)

func workerFixture() (*Data, *DungeonWorkers) {
	d := &Data{tiles: Tiles{0: {2: 1}, 1: {1, 1, 1}, 3: {1, 1, 0}}, Maps: Maps{}, Dungeons: NewActiveDungeons(3)}
	e, _ := parseEncounter("99\t0\t0\t42\t0\t0\t1\t1\t3\t9\t1\t0\t-1\t0")
	d.Encounters = []Encounter{e}
	for i := range 2 {
		d.Maps[Location{0, uint32(42 + i)}] = &Map{Width: 10, Height: 10}
		c := DungeonConfig{Fields: [116]int32{0: int32(77 + i), 4: 10, 6: int32(42 + i), 7: 1, 8: 2, 9: 1, 10: 2, 19: 1, 20: 2, 21: 9, 22: 3, 23: 3, 24: 3, 25: 3, 26: 3, 36: 2, 37: 2, 38: 16, 39: 16, 40: 16, 41: 16, 42: 10, 43: 10, 44: 10, 45: 10, 46: 99, 47: 4, 48: 10}}
		d.Dungeon.Configs = append(d.Dungeon.Configs, c)
	}
	return d, &DungeonWorkers{Queue: NewDungeonQueue(4), Slots: NewDungeonSlots(5)}
}

func launchBuild(t *testing.T, d *Data, w *DungeonWorkers, worker int) *DungeonBuild {
	t.Helper()
	if !w.Queue.Enqueue(int32(77 + worker)) {
		t.Fatal("queue")
	}
	streams := random.New(12344)
	b, err := w.Start(t.Context(), d, worker, "Mine", random.Dungeon{Floor: streams.Battle, Shuffle: streams.Selection}, func(Location, int, int) bool { return true })
	if err != nil || b == nil {
		t.Fatal("start", err)
	}
	t.Cleanup(func() { w.Cancel(b) })
	return b
}

func finishBuild(t *testing.T, d *Data, w *DungeonWorkers, b *DungeonBuild) error {
	t.Helper()
	select {
	case r := <-b.done:
		b.done <- r
	case <-time.After(3 * time.Second):
		t.Fatal("worker stalled")
	}
	ok, err := w.Finish(d, b, 100)
	if !ok {
		t.Fatal("completion missing")
	}
	return err
}

func TestDungeonWorkerStop(t *testing.T) {
	d, w := workerFixture()
	a, b := launchBuild(t, d, w, 0), launchBuild(t, d, w, 1)
	w.Stop()
	w.Stop()
	for _, job := range []*DungeonBuild{a, b} {
		if len(job.done) != 1 || job.ctx.Err() == nil || w.pending[job.job.worker] != nil {
			t.Fatal("generator still running")
		}
		for _, r := range job.reservations {
			if w.Slots.owns(r) {
				t.Fatal("reserved floor retained")
			}
		}
		if done, err := w.Finish(d, job, 100); !done || err != ErrDungeonStale {
			t.Fatal("published canceled job")
		}
	}
	if !w.Queue.Enqueue(77) {
		t.Fatal("queue")
	}
	if job, err := w.Start(t.Context(), d, 0, "", random.Dungeon{}, nil); job != nil || err != nil || len(d.Maps) != 2 {
		t.Fatal("generation after stop")
	}
}

func TestDungeonParallelPublication(t *testing.T) {
	d, w := workerFixture()
	a := launchBuild(t, d, w, 0)
	b := launchBuild(t, d, w, 1)
	if len(d.DungeonEntrances()) != 0 || len(d.Encounters) != 1 || len(d.Maps) != 2 {
		t.Fatal("partial publication")
	}
	for _, job := range []*DungeonBuild{b, a} {
		if err := finishBuild(t, d, w, job); err != nil {
			t.Fatal(err)
		}
		entry, ok := d.Exit(job.exit)
		if !ok || !d.DungeonMatches(entry.Location, job.key) || len(d.Dungeons.NPCs(1, job.key)) != 4 {
			t.Fatal("entry", entry)
		}
		idx, ok := d.EncounterAt(entry.Location, entry.X, entry.Y)
		if !ok || idx < 1 || d.Encounters[idx][1] != job.key.Sequence || d.Encounters[idx][0] != job.key.Config || len(d.Dungeons.Rows(1, job.key).Encounters) != 2 {
			t.Fatal("encounter", idx)
		}
	}
	if len(d.DungeonEntrances()) != 2 {
		t.Fatal("concurrent entrances")
	}
	old, _ := d.Exit(b.exit)
	if !d.ReleaseDungeon(d.Dungeons.lifetimes[b.key], w.Slots) || d.EncounterIndex(0) != -1 || len(d.Dungeons.NPCs(1, b.key)) != 0 || d.FindMap(old.Location) != nil {
		t.Fatal("expired lookup")
	}
	next := launchBuild(t, d, w, 1)
	if !d.ReleaseDungeon(d.Dungeons.lifetimes[a.key], w.Slots) {
		t.Fatal("concurrent release")
	}
	if err := finishBuild(t, d, w, next); err != nil {
		t.Fatal(err)
	}
	if len(d.Encounters) != 5 || len(d.DungeonEntrances()) != 1 || d.Encounters[1][1] != next.key.Sequence {
		t.Fatal("reuse")
	}
}

func TestDungeonWorkerLateResult(t *testing.T) {
	d, w := workerFixture()
	old := launchBuild(t, d, w, 0)
	if !w.Cancel(old) {
		t.Fatal("cancel")
	}
	next := launchBuild(t, d, w, 0)
	if old.reservations[0].ID != next.reservations[0].ID || finishBuild(t, d, w, old) != ErrDungeonStale {
		t.Fatal("late result")
	}
	if err := finishBuild(t, d, w, next); err != nil {
		t.Fatal(err)
	}
	stale := launchBuild(t, d, w, 1)
	d.Maps[stale.exit.Location] = &Map{Width: 10, Height: 10}
	if finishBuild(t, d, w, stale) != ErrDungeonStale || len(d.Maps) != 4 || len(d.Encounters) != 3 || len(d.DungeonEntrances()) != 1 {
		t.Fatal("replaced exit")
	}
	restart := launchBuild(t, d, w, 1)
	d.Dungeons = NewActiveDungeons(3)
	if _, ok := d.Exit(next.exit); ok || d.EncounterIndex(next.key.Config) != -1 {
		t.Fatal("stale direct lookup")
	}
	if finishBuild(t, d, w, restart) != ErrDungeonStale || len(d.DungeonEntrances()) != 0 || len(d.Dungeons.NPCs(1, next.key)) != 0 {
		t.Fatal("restart")
	}
}
