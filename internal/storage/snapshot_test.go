package storage

import (
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
)

type sample []any

func (v sample) Scan(args ...any) error {
	for i, x := range v {
		if err := args[i].(*sql.NullString).Scan(x); err != nil {
			return err
		}
	}
	return nil
}
func TestMainBindings(t *testing.T) {
	cols := strings.Split(mainColumns, ",")
	if len(cols) != 431 || cols[55] != "\x60Crystal\x60" || cols[265] != "\x60CdKey\x60" || strings.Count(placeholders(431), "?") != 431 {
		t.Fatal(len(cols))
	}
	var r, out CharacterRow
	r[0] = Cell{"", true}
	r[49] = Cell{"1", true}
	r[265] = Cell{"中'\\?", true}
	a := bindings(r[:])
	if a[0] != "" || a[1] != nil || scanCells(sample(a), out[:]) != nil || out != r {
		t.Fatal("lossy bind")
	}
	r[0] = Cell{}
	if r.matches(character.Key{Account: "中'\\?", Registration: 1}) != nil || r.matches(character.Key{Account: "b", Registration: 1}) == nil {
		t.Fatal("owner")
	}
}
