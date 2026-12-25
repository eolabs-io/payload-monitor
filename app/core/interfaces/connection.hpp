#ifndef CONNECTION_HPP
#define CONNECTION_HPP

enum class NetworkLink
{
    none,
    wired,
    wifi,
};

/* One way to reach the network. */
class Connection
{
public:
    virtual NetworkLink link() const = 0;

    /* Send traffic this way, joining first if needed. False if it cannot. */
    virtual bool use() = 0;

    /* Stop using it, if that saves anything. */
    virtual void leave() = 0;

protected:
    ~Connection() = default;
};

#endif
