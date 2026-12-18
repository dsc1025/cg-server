package storage

import (
	"database/sql"
	"testing"
)

func TestSharedContracts(t *testing.T) {
	if n, e := accountName("A%'"); e != nil || n != "A/\x60" {
		t.Fatal(n, e)
	}
	a := accountRow{key: "A", account: sql.NullString{String: "A", Valid: true}, password: sql.NullString{String: "p", Valid: true}, used: 1, enabled: 1}
	d, e := a.verify("A", "p")
	if e != nil || len(d) != 36 {
		t.Fatal(e)
	}
	a.password.String = d
	if v, e := a.verify("A", "p"); e != nil || v != "" {
		t.Fatal(e)
	}
	if _, e := a.verify("A", d); e == nil {
		t.Fatal("digest replay")
	}
	a.enabled = 0
	if _, e := a.verify("A", "p"); e == nil {
		t.Fatal("disabled")
	}
	for i := range int32(3) {
		p, e := freePlace(sql.NullInt32{Int32: i, Valid: true})
		if (i == 2) != (e != nil) || i < 2 && p != 1-i {
			t.Fatal(i)
		}
	}
	for _, n := range []int32{-1, 0, 1, 4999, 5000, 1<<31 - 1} {
		lo, hi, e := guildRange(3, n)
		if (n <= 0) != (e != nil) || n > 0 && (lo != 30001 || hi != 30000+min(n, 5000)*2-1) {
			t.Fatal(n)
		}
	}
}
