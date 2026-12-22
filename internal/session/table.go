package session

import (
	"math"
	"strings"
)

const RecoveryFlag uint32 = 1 << 9

type ID struct {
	Slot     int
	Serial   int32
	assigned bool
}
type Entry struct {
	State
	ID             ID
	Busy, Upstream bool
	Last           uint32
	errors         uint32
	limit          int32
	shopSerial     uint64
}
type Table struct {
	capacity int
	extra    string
	limit    int32
	next     int64
	entries  map[int]*Entry
}

func NewTable(capacity int, extra string, limit int32) *Table {
	return &Table{capacity: capacity, extra: extra, limit: limit, entries: make(map[int]*Entry)}
}
func (t *Table) Attach(ip string, now uint32, upstream bool) *Entry {
	if t.next > math.MaxInt32 || len(t.entries) >= t.capacity {
		return nil
	}
	i := 0
	for t.entries[i] != nil {
		i++
	}
	id := ID{Slot: i, Serial: int32(t.next), assigned: true}
	t.next++
	normal := !upstream && ip != t.extra
	if normal && t.capacity-i <= 4 {
		return nil
	}
	e := &Entry{ID: id, Busy: normal && t.capacity-i == 5, Upstream: upstream, Last: now, limit: t.limit}
	t.entries[i] = e
	return e
}
func (t *Table) Find(id ID) *Entry {
	e := t.entries[id.Slot]
	if e == nil || e.ID != id {
		return nil
	}
	return e
}
func (t *Table) Release(id ID) bool {
	e := t.Find(id)
	if e == nil || e.phase == Saving || e.phase == Online {
		return false
	}
	e.phase = Closed
	delete(t.entries, id.Slot)
	return true
}
func (t *Table) Count() int              { return len(t.entries) }
func (e *Entry) Expired(now uint32) bool { return !e.Upstream && now-e.Last > 120 }
func (e *Entry) Allowed() bool           { return e.limit >= 0 && e.errors <= uint32(e.limit) }
func (e *Entry) Reject() bool {
	if e.errors < math.MaxUint32 {
		e.errors++
	}
	return e.Allowed()
}
func (e *Entry) MarkDrop(flags *uint32) {
	if !e.Upstream && flags != nil {
		*flags |= RecoveryFlag
	}
}

func (t *Table) Locked(key string) bool {
	for _, e := range t.entries {
		if e.Locked(key) {
			return true
		}
	}
	return false
}
func (t *Table) AccountInUse(e *Entry) bool {
	for _, other := range t.entries {
		if other != e && other.phase >= Selecting && other.phase <= Saving && strings.EqualFold(string(other.account), string(e.account)) {
			return true
		}
	}
	return false
}

func (t *Table) OnlineElsewhere(e *Entry) bool {
	for _, other := range t.entries {
		if other != e && other.Locked(string(e.account)) {
			return true
		}
	}
	return false
}
