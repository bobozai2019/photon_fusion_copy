extends Node

var position_reads := 0
var position_xz := Vector2.ZERO:
    get:
        position_reads += 1
        return position_xz
var value_reads := 0
var value := 0:
    get:
        value_reads += 1
        return value
var slow_reads := 0
var slow_value := 0:
    get:
        slow_reads += 1
        return slow_value
