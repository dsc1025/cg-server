package resource

import "time"

type DungeonQueue struct {
	ids     []int32
	cursor  [2]int
	current [2]*DungeonJob
}

type DungeonJob struct {
	Config        int32
	worker, index int
}

func NewDungeonQueue(size int) *DungeonQueue {
	q := &DungeonQueue{ids: make([]int32, size)}
	for i := range q.ids {
		q.ids[i] = -1
	}
	return q
}

func (q *DungeonQueue) Enqueue(id int32) bool {
	if id < 0 {
		return false
	}
	for i, v := range q.ids {
		if v < 0 {
			q.ids[i] = id
			return true
		}
	}
	return false
}

func (q *DungeonQueue) Schedule(d *Data, t time.Time) int {
	added := 0
	for i := range d.Dungeon.Configs {
		c := &d.Dungeon.Configs[i]
		if _, ok := d.Dungeon.Times[c.Fields[2]]; ok && c.Due(t, d.Dungeon.Times, d.Dungeons, q.ids) && q.Enqueue(c.Fields[0]) {
			added++
		}
	}
	return added
}

func (q *DungeonQueue) Claim(worker int) *DungeonJob {
	if worker < 0 || worker >= len(q.current) || q.current[worker] != nil {
		return nil
	}
	other := q.current[1-worker]
	for offset := range q.ids {
		i := (q.cursor[worker] + offset) % len(q.ids)
		id := q.ids[i]
		if id < 0 || other != nil && other.Config == id {
			continue
		}
		job := &DungeonJob{id, worker, i}
		q.current[worker] = job
		return job
	}
	return nil
}

func (q *DungeonQueue) Complete(job *DungeonJob) bool {
	if job == nil || q.current[job.worker] != job || q.ids[job.index] != job.Config {
		return false
	}
	q.current[job.worker] = nil
	q.ids[job.index] = -1
	q.cursor[job.worker] = (job.index + 1) % len(q.ids)
	return true
}

type DungeonSlots struct {
	floors []*FloorReservation
}
type FloorReservation struct {
	ID        uint32
	key       DungeonKey
	published bool
}

func NewDungeonSlots(count int) *DungeonSlots {
	return &DungeonSlots{floors: make([]*FloorReservation, count)}
}

func (s *DungeonSlots) Reserve(k DungeonKey) *FloorReservation {
	for i := 1; i < len(s.floors); i++ {
		if s.floors[i] == nil {
			r := &FloorReservation{ID: uint32(i), key: k}
			s.floors[i] = r
			return r
		}
	}
	return nil
}
func (s *DungeonSlots) owns(r *FloorReservation) bool {
	return r != nil && r.ID > 0 && int(r.ID) < len(s.floors) && s.floors[r.ID] == r
}
func (s *DungeonSlots) Cancel(r *FloorReservation) bool {
	if !s.owns(r) || r.published {
		return false
	}
	s.floors[r.ID] = nil
	return true
}
func (s *DungeonSlots) Publish(d *Data, r *FloorReservation, m *Map) bool {
	if !s.owns(r) || r.published || m == nil || m.ID != r.ID || m.DungeonID != r.key.Config || m.Sequence != r.key.Sequence || d.Maps == nil {
		return false
	}
	loc := Location{1, r.ID}
	if d.Maps[loc] != nil {
		return false
	}
	d.Maps[loc] = m
	r.published = true
	return true
}
