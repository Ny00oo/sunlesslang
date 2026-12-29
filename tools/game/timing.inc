        run hit:Bool := (I.Pressed [32] [] [])
        when hit do set score := (Step score x) end
        set clock := (add clock (min ms 250))
        set phase := (rem (add phase (div clock @SPEED@)) 16)
        set clock := (rem clock @SPEED@)
        set x := (if (le phase 8) phase (sub 16 phase))
