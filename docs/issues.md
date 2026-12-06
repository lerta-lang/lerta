# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A spread of a call with type arguments is not seen in braces

`item_ends_with_spread` in compiler/parser/compound.lerta scans for the `...` that ends an item, taking a `,` at depth 0 for its end. `<` is no bracket there, so the `,` between type arguments ends the scan: `{ Map<String, Int>([])..., 'a': 1 }` fails with "a spread `xs...` can only be an item of an array or an argument of a variadic parameter". A spread of an anonymous struct had the same scan. To fix: count the `<` and `>` of type arguments in the scan, as the parser tells them from comparisons, or parse the item and look for `...` after it.

## A last anonymous struct parameter's default is not used

`gathered_of` in compiler/checker/arguments.lerta takes a call that leaves out a last parameter of an anonymous struct whose fields are all optional for one of named parameters, and gives it a struct of nils, so the parameter's default is never computed: with `f := (x: Int, o: { a: Int?, b: Int? } = { a: 1, b: 2 })`, `f(1)` sees `o.a` nil, not 1. To fix: gather none where the parameter has a default, so that the call calls the entry for the defaults.
