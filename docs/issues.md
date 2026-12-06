# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A spread of a call with type arguments is not seen in braces

`item_ends_with_spread` in compiler/parser/compound.lerta scans for the `...` that ends an item, taking a `,` at depth 0 for its end. `<` is no bracket there, so the `,` between type arguments ends the scan: `{ Map<String, Int>([])..., 'a': 1 }` fails with "a spread `xs...` can only be an item of an array or an argument of a variadic parameter". A spread of an anonymous struct had the same scan. To fix: count the `<` and `>` of type arguments in the scan, as the parser tells them from comparisons, or parse the item and look for `...` after it.
