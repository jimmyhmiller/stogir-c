#include <string.h>

#define SPELL(x) #x
#define GLUE(x, y) x ## y
#define \u03b1 23

int main(void)
<%
    int \U000003B2 = α;
    int sumβ = β + \u03b1;
    int values GLUE(<, :) 2 GLUE(:, >) = { 11, sum\u03b2 };
    if (values<:1:> != 46) return 1;
    if (strcmp(SPELL(<% <: :> %> %: %:%:), "<% <: :> %> %: %:%:")) return 2;
    return GLUE(sum, β) != 46;
%>
