#ifndef UR108_H
#define UR108_H

/* UR-108 data recorder: SparkFun Qwiic OpenLog, DEV-15164. */
class Ur108
{
public:
    /* Append a line to STARFALL.CSV on the microSD card, writing the header first
     * whenever the file has just been opened. Returns false if there is no logger
     * or no card; the next call opens it again. */
    bool append(const char *header, const char *line);

private:
    bool started_ = false;
};

#endif
