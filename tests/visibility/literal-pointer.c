/* The compressed kernel and EFI stub reject absolute relocations. */
static const char *const message = "an error" + 3;

const char *description(void)
{
    static const char *const fallback = "unknown";
    return fallback;
}

const char *detail(void)
{
    return message;
}

#ifdef EXPOSE
const char *const *address(void)
{
    return &message;
}
#endif

int main(void)
{
#ifdef EXPOSE
    if (*address() != detail())
        return 1;
#endif
    return description()[0] != 'u' || detail()[0] != 'e' || detail()[5] != 0;
}
