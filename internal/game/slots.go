package game

import (
	"errors"
	"math"
)

type Handle[T any] struct {
	number     int
	generation uint64
	pool       *Slots[T]
}

func (h Handle[T]) Number() int { return h.number }

type slot[T any] struct {
	generation uint64
	value      *T
}

// Slots is owned by the game loop. A borrowed value expires on release.
type Slots[T any] struct {
	base, limit int
	entries     []slot[T]
	free        []int
}

func NewSlots[T any](base, capacity int) (*Slots[T], error) {
	if base < 0 || capacity < 0 || capacity > math.MaxInt32-base {
		return nil, errors.New("invalid slot range")
	}
	return &Slots[T]{base: base, limit: capacity}, nil
}

func (s *Slots[T]) Acquire(value T) (Handle[T], bool) {
	i := len(s.entries)
	if i == s.limit && len(s.free) > 0 {
		i = s.free[0]
		s.free = s.free[1:]
	} else {
		if i == s.limit {
			return Handle[T]{}, false
		}
		s.entries = append(s.entries, slot[T]{})
	}
	e := &s.entries[i]
	e.generation++
	e.value = &value
	return Handle[T]{s.base + i, e.generation, s}, true
}

func (s *Slots[T]) Lookup(h Handle[T]) (*T, bool) {
	if h.pool != s || h.generation == 0 {
		return nil, false
	}
	e := &s.entries[h.number-s.base]
	if e.generation != h.generation || e.value == nil {
		return nil, false
	}
	return e.value, true
}

func (s *Slots[T]) Release(h Handle[T]) bool {
	if _, ok := s.Lookup(h); !ok {
		return false
	}
	i := h.number - s.base
	s.entries[i].value = nil
	s.free = append(s.free, i)
	return true
}
