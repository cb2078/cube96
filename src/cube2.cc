#pragma once

#include "cube.hh"

class Cube2 {
    Cube2(Cube c, Cube d, int is_normal = 0) :
        norm(c), inv(d), is_normal(is_normal)
    {
    }

public:
    Cube norm, inv;
    int is_normal;

    Cube2() : Cube2(Cube(), Cube())
    {
    }

    Cube2(Cube c) : Cube2(c, ~c)
    {
    }

    Cube2 move(int m) const
    {
        return Cube2(norm.move(m), inv.pre_move(m));
    }

    Cube2 pre_move(int m) const
    {
        return Cube2(norm.pre_move(m), inv.move(m));
    }

    Cube2 sym(int s) const
    {
        Cube2 c(norm.sym(s % 48), inv.sym(s % 48), is_normal);
        return s < 48 ? c : ~c;
    }

    Cube2 operator~() const
    {
        return Cube2(inv, norm, !is_normal);
    }
};
