package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
)

type Rows [][]Cell
type Bundle struct {
	Main                          CharacterRow
	Skills, Contacts, Items, Pets Rows
}

func cloneRows(rows Rows) Rows {
	out := slices.Clone(rows)
	for i, r := range rows {
		out[i] = slices.Clone(r)
	}
	return out
}
func (b Bundle) clone() Bundle {
	return Bundle{b.Main, cloneRows(b.Skills), cloneRows(b.Contacts), cloneRows(b.Items), cloneRows(b.Pets)}
}

type Snapshot struct {
	key  character.Key
	data Bundle
}

func (b Bundle) Freeze(k character.Key, state character.State) (Snapshot, error) {
	if e := b.Main.matches(k); e != nil {
		return Snapshot{}, e
	}
	r, e := b.Main.Merge(state)
	if e != nil {
		return Snapshot{}, e
	}
	if e = r.matches(k); e != nil {
		return Snapshot{}, e
	}
	b.Main = r
	return Snapshot{k, b.clone()}, nil
}
func (s Snapshot) Copy() Bundle { return s.data.clone() }
