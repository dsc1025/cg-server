package storage

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestReviewDetectsConcurrentReuse(t *testing.T) {
	p := &probe{script: &script{guildRows: []Rows{{{value(1)}}}}}
	db, err := openPool(t.Context(), p)
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	status, err := db.FinishReview(t.Context(), Review{Operation: 11, GlobalID: 1010001, LastAccess: 17, Status: ReviewMatched})
	if status != ReviewConflict || err != nil || p.commits != 1 {
		t.Fatal(status, err)
	}
}

func TestDissolveGuildTransaction(t *testing.T) {
	r, _ := NewGuildReview(1, 10001, 17)
	leader := character.Key{Account: "leader"}
	for i := 0; i <= 13; i++ {
		sc := &script{fail: i, noChange: 0}
		if i == 0 {
			sc.noChange = 3
		}
		p := &probe{script: sc}
		db, err := openPool(t.Context(), p)
		if err != nil {
			t.Fatal(err)
		}
		_, err = db.DissolveGuild(t.Context(), r, leader)
		db.Close()
		if err == nil || p.rollbacks != 1 || p.commits != 0 || i > 0 && len(sc.calls) != i {
			t.Fatal(i, err, sc.calls)
		}
	}
	row := []Cell{value(10001), value(1010001), value(17), value(17), value(0), value(0)}
	sc := &script{guildRows: []Rows{{{value(11)}}, {row}}}
	p := &probe{script: sc, commitErr: errors.New("lost")}
	db, err := openPool(t.Context(), p)
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	r, err = db.DissolveGuild(t.Context(), r, leader)
	if err != nil || r.Operation != 11 || p.commits != 1 || len(sc.calls) != 14 {
		t.Fatal(r, err, sc.calls)
	}
	for i := -2; i < len(row); i++ {
		test := append([]Cell(nil), row...)
		want := ReviewConflict
		if i < 0 {
			want = ReviewPending
			if i == -1 {
				test[3] = Cell{}
			}
		} else {
			test[i] = value(1)
		}
		sc.guildRows = []Rows{{test}}
		if i == -2 {
			sc.guildRows = []Rows{nil}
		}
		got, err := db.CheckGuildReview(t.Context(), r)
		if err != nil || got != want {
			t.Fatal(i, got, err)
		}
	}
}
