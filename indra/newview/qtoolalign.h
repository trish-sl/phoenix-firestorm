/**
 * @file qtoolalign.h
 * @brief A tool to align objects
 */

#ifndef Q_QTOOLALIGN_H
#define Q_QTOOLALIGN_H

#include "lltool.h"
#include "llbbox.h"

class LLViewerObject;
class LLPickInfo;
class LLToolSelectRect;

class QToolAlign : public LLTool, public LLSingleton<QToolAlign>
{
    LLSINGLETON(QToolAlign);
    virtual ~QToolAlign() = default;

public:
    void handleSelect() override;
    void handleDeselect() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    void render() override;
    bool canAffectSelection();

    static void pickCallback(const LLPickInfo& pick_info);

private:
    void align();
    void computeManipulatorSize();
    void renderManipulators();
    bool findSelectedManipulator(S32 x, S32 y);

    LLBBox mBBox;
    F32    mManipulatorSize{ 0.f };
    S32    mHighlightedAxis{ -1 };
    F32    mHighlightedDirection{ 0.f };
    bool   mForce{ false };
};

#endif // Q_QTOOLALIGN_H
