package protocol

import (
	"slices"
	"testing"
)

func TestFields(t *testing.T) {
	for _, v := range []int32{-2147483648, -62, 0, 61, 62, 2147483647} {
		if Integer(Number(v)) != v {
			t.Fatal(v)
		}
	}
	if Integer("1?") != 0 || Timing("-1") != 0 || Timing("Z") != 61 {
		t.Fatal("integer")
	}
	for _, s := range []string{"", "a\\ \r\n中", "\xa4\x5c"} {
		if Unescape(Escape(s)) != s {
			t.Fatal(s)
		}
	}
	if Unescape("\\q\\") != "\\\\" || string(Echo("x\\Sy")) != "LOh x\\Sy \n" {
		t.Fatal("echo")
	}
	line := "A\x17b  \r\n"
	if !slices.Equal(Fields(line, false), []string{"A", "b", "", ""}) || len(Fields(line, true)) != 3 {
		t.Fatal("fields")
	}
	if _, _, e := Line([]byte("\xa4\xa4\n"), false); e == nil {
		t.Fatal("invalid UTF8")
	}
	if _, n, e := Line([]byte("\xa4\xa4\n"), true); e != nil || n != 3 {
		t.Fatal("byte length")
	}
}
