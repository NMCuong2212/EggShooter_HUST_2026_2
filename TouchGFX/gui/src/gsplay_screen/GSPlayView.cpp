#include <gui/gsplay_screen/GSPlayView.hpp>
#include <images/BitmapDatabase.hpp>
#include <stdlib.h>
#ifndef SIMULATOR
#include "stm32f4xx_hal.h"
#include "main.h"
#endif
#include <math.h>
#include <touchgfx/Unicode.hpp>

#ifdef SIMULATOR
uint32_t gSeed = 12345;
#else
extern uint32_t gSeed;
#endif

extern "C" void Joystick_Read(uint8_t *outX, uint8_t *outY);
extern "C" uint8_t Button_IsPressed(void);

#ifdef SIMULATOR
extern "C" void Joystick_Read(uint8_t *outX, uint8_t *outY)
{
    *outX = 127;
    *outY = 127;
}
extern "C" uint8_t Button_IsPressed(void)
{
    return 0;
}
#endif

// Tốc độ bay của viên bóng (pixel/tick)
static const float BULLET_SPEED = 6.0f;

// Số quả tối thiểu trong 1 nhóm cùng màu để nổ
static const int MIN_GROUP_TO_POP = 3;

GSPlayView::GSPlayView()
{
    yOffset = -250;
    isDropping = true;
    tickCounter = 0;
    rowTimerTicks = 0;

    isBulletFlying = false;
    bulletX = 0.0f;
    bulletY = 0.0f;
    bulletVX = 0.0f;
    bulletVY = 0.0f;
    bulletColor = 0;
    wasButtonPressed = false;

    currentEggColor = 0;
    nextEggColor = 0;
    vibrationTicks = 0;
}

uint32_t GSPlayView::Random()
{
    gSeed = gSeed * 1103515245 + 12345;
    return gSeed;
}

void GSPlayView::SetEggBitmap(touchgfx::Image& img, uint8_t color)
{
    switch(color)
    {
    case 0:
        img.setBitmap(touchgfx::Bitmap(BITMAP_GREEN_ID));
        break;
    case 1:
        img.setBitmap(touchgfx::Bitmap(BITMAP_PINK_ID));
        break;
    case 2:
        img.setBitmap(touchgfx::Bitmap(BITMAP_YELLOW_ID));
        break;
    default:
        img.setBitmap(touchgfx::Bitmap(BITMAP_BUBBLEPOINT_ID));
        break;
    }
    img.invalidate();
}

void GSPlayView::RollNextEgg()
{
    bool presentColors[4] = { false };
    int numPresent = 0;

    for(int r = 0; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            if(grid[r][c] != EMPTY_CELL && grid[r][c] < 4)
            {
                if(!presentColors[grid[r][c]])
                {
                    presentColors[grid[r][c]] = true;
                    numPresent++;
                }
            }
        }
    }

    if(numPresent > 0)
    {
        uint8_t pool[4];
        int poolSize = 0;
        for(int i = 0; i < 4; i++)
        {
            if(presentColors[i])
            {
                pool[poolSize++] = i;
            }
        }
        Random();
        nextEggColor = pool[(Random() >> 24) % poolSize];
    }
    else
    {
        Random();
        nextEggColor = (Random() >> 24) % 4;
    }
    SetEggBitmap(nextEgg, nextEggColor);
}

void GSPlayView::UpdateActiveColors()
{
    bool presentColors[4] = { false };
    int numPresent = 0;

    for(int r = 0; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            if(grid[r][c] != EMPTY_CELL && grid[r][c] < 4)
            {
                if(!presentColors[grid[r][c]])
                {
                    presentColors[grid[r][c]] = true;
                    numPresent++;
                }
            }
        }
    }

    if(numPresent == 0)
    {
        // Repopulate the grid (just like at startup)
        int stage = presenter->getSelectedStage();
        int maxInitialRows = 3;
        if (stage == 2)
        {
            maxInitialRows = 4;
        }
        else if (stage == 3)
        {
            maxInitialRows = 5;
        }

        // Hang 0 luon de TRONG
        for(int c = 0; c < COLS; c++)
        {
            grid[0][c] = EMPTY_CELL;
        }

        for(int r = 1; r < ROWS; r++)
        {
            for(int c = 0; c < COLS; c++)
            {
                if(r < maxInitialRows)
                {
                    uint8_t bestColor = 0;
                    int minGroupSize = 999;

                    // Shuffle colors to keep color distribution random
                    uint8_t colors[4] = {0, 1, 2, 3};
                    for (int i = 3; i > 0; i--)
                    {
                        Random();
                        int j = (Random() >> 16) % (i + 1);
                        uint8_t temp = colors[i];
                        colors[i] = colors[j];
                        colors[j] = temp;
                    }

                    // Try each color and find one that keeps the group size <= 2
                    for (int i = 0; i < 4; i++)
                    {
                        uint8_t testColor = colors[i];
                        grid[r][c] = testColor;

                        int tempRows[ROWS * COLS];
                        int tempCols[ROWS * COLS];
                        int groupCount = FindConnectedGroup(r, c, testColor, tempRows, tempCols);

                        grid[r][c] = EMPTY_CELL; // Restore

                        if (groupCount <= 2)
                        {
                            bestColor = testColor;
                            break;
                        }

                        if (groupCount < minGroupSize)
                        {
                            minGroupSize = groupCount;
                            bestColor = testColor;
                        }
                    }

                    grid[r][c] = bestColor;
                }
                else
                {
                    grid[r][c] = EMPTY_CELL;
                }
            }
        }

        // Truot khoi trung xuong tu tren
        yOffset = -250;
        isDropping = true;
        tickCounter = 0;
        rowTimerTicks = 0;

        RenderGrid();

        // Cap nhat lai active colors cho song moi
        UpdateActiveColors();
        return;
    }

    uint8_t pool[4];
    int poolSize = 0;
    for(int i = 0; i < 4; i++)
    {
        if(presentColors[i])
        {
            pool[poolSize++] = i;
        }
    }

    bool currentValid = false;
    for(int i = 0; i < poolSize; i++)
    {
        if(currentEggColor == pool[i])
        {
            currentValid = true;
            break;
        }
    }
    if(!currentValid)
    {
        Random();
        currentEggColor = pool[(Random() >> 24) % poolSize];
        SetEggBitmap(currentEgg, currentEggColor);
    }

    bool nextValid = false;
    for(int i = 0; i < poolSize; i++)
    {
        if(nextEggColor == pool[i])
        {
            nextValid = true;
            break;
        }
    }
    if(!nextValid)
    {
        Random();
        nextEggColor = pool[(Random() >> 24) % poolSize];
        SetEggBitmap(nextEgg, nextEggColor);
    }
}

void GSPlayView::AddNewRow()
{
    // 1. Shift all rows down by 1.
    for(int r = ROWS - 1; r > 0; r--)
    {
        for(int c = 0; c < COLS; c++)
        {
            grid[r][c] = grid[r - 1][c];
        }
    }

    // 2. Generate a new row 0 using active colors from the rest of the grid.
    bool presentColors[4] = { false };
    int numPresent = 0;
    for(int r = 1; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            if(grid[r][c] != EMPTY_CELL && grid[r][c] < 4)
            {
                if(!presentColors[grid[r][c]])
                {
                    presentColors[grid[r][c]] = true;
                    numPresent++;
                }
            }
        }
    }

    uint8_t pool[4];
    int poolSize = 0;
    if(numPresent > 0)
    {
        for(int i = 0; i < 4; i++)
        {
            if(presentColors[i])
            {
                pool[poolSize++] = i;
            }
        }
    }

    for(int c = 0; c < COLS; c++)
    {
        if(poolSize > 0)
        {
            Random();
            grid[0][c] = pool[(Random() >> 24) % poolSize];
        }
        else
        {
            Random();
            grid[0][c] = (Random() >> 24) % 4;
        }
    }

    // 3. Render grid.
    RenderGrid();

    // 4. Check for Game Over immediately.
    if(CheckGameOver())
    {
        application().gotoGSMenuScreenBlockTransition();
    }
}

bool GSPlayView::CheckGameOver()
{
    // Game Over if there is any egg in the last row (index ROWS - 1)
    for(int c = 0; c < COLS; c++)
    {
        if(grid[ROWS - 1][c] != EMPTY_CELL)
        {
            return true;
        }
    }
    return false;
}

void GSPlayView::UpdateScoreText()
{
    touchgfx::Unicode::snprintf(scoreBuffer, 16, "%d", score);
    Score.setWildcard1(scoreBuffer);
    Score.resizeToCurrentText();
    Score.invalidate();

    presenter->saveHighScore(score);
}

void GSPlayView::setupScreen()
{
    GSPlayViewBase::setupScreen();

    // Rung thu 1.5 giay khi vao game de test phan cung va ket noi
    vibrationTicks = 90;
#ifndef SIMULATOR
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_5, GPIO_PIN_SET);
#endif

    // Set width to avoid cropping wildcard value
    Score.setWidth(200);

    // Get selected stage difficulty
    int stage = presenter->getSelectedStage();
    if (stage == 1)
    {
        rowDropIntervalTicks = 1800; // 30 seconds
    }
    else if (stage == 2)
    {
        rowDropIntervalTicks = 1200; // 20 seconds
    }
    else // stage == 3
    {
        rowDropIntervalTicks = 720;  // 12 seconds
    }

    containerGrid.setPosition(0, 30, 240, 220);
    rowTimerTicks = 0;
    score = 0;
    UpdateScoreText();

    // Hàng 0 luôn để TRỐNG, làm vùng đệm để viên đạn luôn có chỗ dính ngay từ đầu game.
    // Lưới các quả trứng "thật" bắt đầu từ hàng 1.
    for(int c = 0; c < COLS; c++)
    {
        grid[0][c] = EMPTY_CELL;
    }

    int maxInitialRows = 3;
    if (stage == 2)
    {
        maxInitialRows = 4;
    }
    else if (stage == 3)
    {
        maxInitialRows = 5;
    }

    for(int r = 1; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            if(r < maxInitialRows)
            {
                uint8_t bestColor = 0;
                int minGroupSize = 999;

                // Shuffle colors to keep color distribution random
                uint8_t colors[4] = {0, 1, 2, 3};
                for (int i = 3; i > 0; i--)
                {
                    Random();
                    int j = (Random() >> 16) % (i + 1);
                    uint8_t temp = colors[i];
                    colors[i] = colors[j];
                    colors[j] = temp;
                }

                // Try each color and find one that keeps the group size <= 2
                for (int i = 0; i < 4; i++)
                {
                    uint8_t testColor = colors[i];
                    grid[r][c] = testColor;

                    int tempRows[ROWS * COLS];
                    int tempCols[ROWS * COLS];
                    int groupCount = FindConnectedGroup(r, c, testColor, tempRows, tempCols);

                    grid[r][c] = EMPTY_CELL; // Restore

                    if (groupCount <= 2)
                    {
                        bestColor = testColor;
                        break;
                    }

                    if (groupCount < minGroupSize)
                    {
                        minGroupSize = groupCount;
                        bestColor = testColor;
                    }
                }

                grid[r][c] = bestColor;
            }
            else
            {
                grid[r][c] = EMPTY_CELL;
            }
        }
    }

    int index = 0;

    for(int r = 0; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            containerGrid.add(eggs[index]);
            index++;
        }
    }
    for(int i = 0; i < 8; i++)
    {
        aimDots[i].setBitmap(
            touchgfx::Bitmap(BITMAP_DOTS_ID)
        );

        add(aimDots[i]);
    }
    UpdateAim();

    RenderGrid();

    // ----- KHỞI TẠO VIÊN BÓNG BẮN (đang bay) -----
    bullet.setBitmap(touchgfx::Bitmap(BITMAP_GREEN_ID));
    bullet.setVisible(false);
    add(bullet);

    // ----- KHỞI TẠO MÀU QUẢ HIỆN TẠI VÀ KẾ TIẾP -----
    Random();
    currentEggColor = (Random() >> 24) % 4;
    SetEggBitmap(currentEgg, currentEggColor);

    RollNextEgg();
}

void GSPlayView::RenderGrid()
{
    int index = 0;

    for(int r = 0; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            // Ô trống (đã nổ) -> ẩn hẳn, không vẽ
            if(grid[r][c] == EMPTY_CELL)
            {
                eggs[index].setVisible(false);
                eggs[index].invalidate();
                index++;
                continue;
            }

            switch(grid[r][c])
            {
            case 0:
                eggs[index].setBitmap(touchgfx::Bitmap(BITMAP_GREEN_ID));
                break;

            case 1:
                eggs[index].setBitmap(touchgfx::Bitmap(BITMAP_PINK_ID));
                break;

            case 2:
                eggs[index].setBitmap(touchgfx::Bitmap(BITMAP_YELLOW_ID));
                break;

            default:
                eggs[index].setBitmap(touchgfx::Bitmap(BITMAP_BUBBLEPOINT_ID));
                break;
            }

            int x = c * CELL_W + ((r % 2) ? 16 : 0);
            int y = r * CELL_H + yOffset;

            eggs[index].setXY(x, y);

            if(y > -32 && y < 200)
            {
                eggs[index].setVisible(true);
            }
            else
            {
                eggs[index].setVisible(false);
            }

            eggs[index].invalidate();

            index++;
        }
    }

    containerGrid.invalidate();
}

void GSPlayView::handleTickEvent()
{
    // ----- CẬP NHẬT RUNG ĐỘNG CƠ -----
    if (vibrationTicks > 0)
    {
        vibrationTicks--;
        if (vibrationTicks == 0)
        {
#ifndef SIMULATOR
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_5, GPIO_PIN_RESET);
#endif
        }
    }

#ifndef SIMULATOR
    // ----- ĐỌC JOYSTICK -----
    uint8_t joyX, joyY;
    Joystick_Read(&joyX, &joyY);

    float normalized = joyX / 255.0f;
    gunAngle = 150.0f - normalized * 120.0f;

    if(gunAngle < 30) gunAngle = 30;
    if(gunAngle > 150) gunAngle = 150;

    UpdateAim();

    // ----- KIỂM TRA NÚT BẮN -----
    uint8_t isPressed = Button_IsPressed();

    if(isPressed && !wasButtonPressed)
    {
        FireBullet();
    }
    wasButtonPressed = isPressed;
#endif

    // ----- CẬP NHẬT VIÊN BÓNG ĐANG BAY -----
    UpdateBullet();

    if(!isDropping)
    {
        rowTimerTicks++;
        if(rowTimerTicks >= rowDropIntervalTicks)
        {
            rowTimerTicks = 0;
            AddNewRow();
        }
        return;
    }

    tickCounter++;

    if(tickCounter >= 2)
    {
        tickCounter = 0;

        yOffset += 3;

        if(yOffset >= FINAL_OFFSET)
        {
            yOffset = FINAL_OFFSET;
            isDropping = false;
        }

        RenderGrid();
    }
}

void GSPlayView::UpdateAim()
{
    float rad = gunAngle * 3.1415926f / 180.0f;

    int startX = 104;
    int startY = 250;

    for(int i = 0; i < 8; i++)
    {
        int distance = (i + 1) * 20;

        int x = startX + cosf(rad) * distance;
        int y = startY - sinf(rad) * distance;

        aimDots[i].setXY(x, y);
        aimDots[i].invalidate();
    }
}

void GSPlayView::FireBullet()
{
    if(isBulletFlying)
        return;

    float rad = gunAngle * 3.1415926f / 180.0f;

    bulletX = 104.0f;
    bulletY = 250.0f;

    bulletVX = cosf(rad) * BULLET_SPEED;
    bulletVY = -sinf(rad) * BULLET_SPEED;

    // Lưu màu của viên đạn NGAY LÚC NÀY (trước khi currentEggColor bị đổi sang quả mới)
    bulletColor = currentEggColor;

    SetEggBitmap(bullet, bulletColor);

    bullet.setXY((int)bulletX, (int)bulletY);
    bullet.setVisible(true);
    bullet.invalidate();

    isBulletFlying = true;

    currentEggColor = nextEggColor;
    SetEggBitmap(currentEgg, currentEggColor);

    RollNextEgg();
}

void GSPlayView::UpdateBullet()
{
    if(!isBulletFlying)
        return;

    bulletX += bulletVX;
    bulletY += bulletVY;

    // Va chạm trái/phải màn hình -> nảy lại (đơn giản hoá: đảo vận tốc X)
    if(bulletX < 0.0f)
    {
        bulletX = 0.0f;
        bulletVX = -bulletVX;
    }
    else if(bulletX > 240.0f - 32.0f)
    {
        bulletX = 240.0f - 32.0f;
        bulletVX = -bulletVX;
    }

    // Bảo vệ biên dưới (nếu bắn xuống hoặc đạn trôi)
    if(bulletY > 320.0f)
    {
        isBulletFlying = false;
        bullet.setVisible(false);
        bullet.invalidate();
        return;
    }

    // Kiểm tra va chạm với lưới hoặc "trần" trên cùng
    if(CheckBulletCollision())
    {
        // Đã xử lý xong (dính lưới hoặc nổ nhóm), dừng viên đạn
        isBulletFlying = false;
        bullet.setVisible(false);
        bullet.invalidate();
        return;
    }

    // Phòng hờ: nếu vì lý do gì đó viên đạn vượt qua cả vùng trần mà chưa được
    // CheckBulletCollision() bắt được (ví dụ yOffset thay đổi giữa lúc bắn),
    // ép buộc gắn nó vào hàng 0 ngay tại đây, không để biến mất vô ích.
    if(bulletY < (float)GRID_Y + (float)yOffset - (float)CELL_H)
    {
        int forceCol;
        float colOffset = 0.0f; // hàng 0 luôn offset = 0
        float bulletCenterX = bulletX + (float)CELL_W / 2.0f;
        forceCol = (int)roundf((bulletCenterX - colOffset) / (float)CELL_W);
        if(forceCol < 0) forceCol = 0;
        if(forceCol >= COLS) forceCol = COLS - 1;

        // Tìm hàng gần trần nhất còn trống tại cột này
        int forceRow = 0;
        while(forceRow < ROWS && grid[forceRow][forceCol] != EMPTY_CELL)
        {
            forceRow++;
        }

        if(forceRow < ROWS)
        {
            grid[forceRow][forceCol] = bulletColor;
            RenderGrid();

            int groupRows[ROWS * COLS];
            int groupCols[ROWS * COLS];
            int groupCount = FindConnectedGroup(forceRow, forceCol, grid[forceRow][forceCol], groupRows, groupCols);

            if(groupCount >= MIN_GROUP_TO_POP)
            {
                RemoveGroup(groupRows, groupCols, groupCount);
                RenderGrid();
                score += groupCount * 10;
                UpdateScoreText();
                UpdateActiveColors();
            }

            if(CheckGameOver())
            {
                application().gotoGSMenuScreenBlockTransition();
                isBulletFlying = false;
                bullet.setVisible(false);
                bullet.invalidate();
                return;
            }
        }

        isBulletFlying = false;
        bullet.setVisible(false);
        bullet.invalidate();
        return;
    }

    bullet.setXY((int)bulletX, (int)bulletY);
    bullet.invalidate();
}

// ========================= LOGIC VA CHẠM + NỔ BÓNG =========================

void GSPlayView::PixelToCell(float x, float y, int &outRow, int &outCol)
{
    // Hàng được tính trước (vì offset cột phụ thuộc vào hàng chẵn/lẻ)
    int row = (int)roundf((y - (float)GRID_Y - yOffset) / (float)CELL_H);

    if(row < 0) row = 0;
    if(row >= ROWS) row = ROWS - 1;

    float colOffset = (row % 2) ? 16.0f : 0.0f;
    int col = (int)roundf((x - colOffset) / (float)CELL_W);

    if(col < 0) col = 0;
    if(col >= COLS) col = COLS - 1;

    outRow = row;
    outCol = col;
}

void GSPlayView::CellToPixelCenter(int row, int col, float &outX, float &outY)
{
    float colOffset = (row % 2) ? 16.0f : 0.0f;
    // +CELL_W/2, +CELL_H/2 để lấy tâm ô thay vì góc trên-trái
    outX = col * (float)CELL_W + colOffset + (float)CELL_W / 2.0f;
    outY = (float)GRID_Y + row * (float)CELL_H + yOffset + (float)CELL_H / 2.0f;
}

int GSPlayView::GetNeighbors(int row, int col, int outRows[6], int outCols[6])
{
    int count = 0;

    // Lân cận cùng hàng: trái, phải
    int sameRowOffsets[2][2] = { {0, -1}, {0, 1} };

    // Lân cận hàng trên/dưới: phụ thuộc parity (hàng chẵn/lẻ) do lưới lệch
    // Hàng lẻ (offset +16, lệch phải so với hàng chẵn): hàng trên/dưới lân cận là (col, col+1)
    // Hàng chẵn: hàng trên/dưới lân cận là (col-1, col)
    int diagOffsets[2];
    if(row % 2 == 0)
    {
        diagOffsets[0] = -1; // col - 1
        diagOffsets[1] = 0;  // col
    }
    else
    {
        diagOffsets[0] = 0;  // col
        diagOffsets[1] = 1;  // col + 1
    }

    // Cùng hàng
    for(int i = 0; i < 2; i++)
    {
        int nr = row + sameRowOffsets[i][0];
        int nc = col + sameRowOffsets[i][1];
        if(nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS)
        {
            outRows[count] = nr;
            outCols[count] = nc;
            count++;
        }
    }

    // Hàng trên (row - 1)
    for(int i = 0; i < 2; i++)
    {
        int nr = row - 1;
        int nc = col + diagOffsets[i];
        if(nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS)
        {
            outRows[count] = nr;
            outCols[count] = nc;
            count++;
        }
    }

    // Hàng dưới (row + 1)
    for(int i = 0; i < 2; i++)
    {
        int nr = row + 1;
        int nc = col + diagOffsets[i];
        if(nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS)
        {
            outRows[count] = nr;
            outCols[count] = nc;
            count++;
        }
    }

    return count;
}

int GSPlayView::FindConnectedGroup(int row, int col, uint8_t color, int outRows[ROWS * COLS], int outCols[ROWS * COLS])
{
    bool visited[ROWS][COLS];
    for(int r = 0; r < ROWS; r++)
        for(int c = 0; c < COLS; c++)
            visited[r][c] = false;

    // Stack thủ công cho DFS (tránh đệ quy, an toàn cho stack MCU nhỏ)
    int stackRows[ROWS * COLS];
    int stackCols[ROWS * COLS];
    int stackTop = 0;

    stackRows[stackTop] = row;
    stackCols[stackTop] = col;
    stackTop++;
    visited[row][col] = true;

    int count = 0;

    while(stackTop > 0)
    {
        stackTop--;
        int curR = stackRows[stackTop];
        int curC = stackCols[stackTop];

        outRows[count] = curR;
        outCols[count] = curC;
        count++;

        int neighborRows[6], neighborCols[6];
        int nCount = GetNeighbors(curR, curC, neighborRows, neighborCols);

        for(int i = 0; i < nCount; i++)
        {
            int nr = neighborRows[i];
            int nc = neighborCols[i];

            if(visited[nr][nc])
                continue;

            if(grid[nr][nc] == color)
            {
                visited[nr][nc] = true;
                stackRows[stackTop] = nr;
                stackCols[stackTop] = nc;
                stackTop++;
            }
        }
    }

    return count;
}

void GSPlayView::RemoveGroup(int rows[], int cols[], int count)
{
    for(int i = 0; i < count; i++)
    {
        int r = rows[i];
        int c = cols[i];
        grid[r][c] = EMPTY_CELL;
    }

    if (count > 0)
    {
        vibrationTicks = 30; // Rung trong 30 ticks (~500ms) de dong co kip chay
#ifndef SIMULATOR
        HAL_GPIO_WritePin(GPIOD, GPIO_PIN_5, GPIO_PIN_SET);
#endif
    }
}

bool GSPlayView::CheckBulletCollision()
{
    float collideRadius = (float)CELL_H * 0.9f;

    // ----- 1. Tìm ô ĐÃ CÓ QUẢ gần viên đạn nhất, trong bán kính va chạm -----
    int hitRow = -1, hitCol = -1;
    float bestHitDistSq = 1e9f;

    float bulletCenterX = bulletX + (float)CELL_W / 2.0f;
    float bulletCenterY = bulletY + (float)CELL_H / 2.0f;

    for(int r = 0; r < ROWS; r++)
    {
        for(int c = 0; c < COLS; c++)
        {
            if(grid[r][c] == EMPTY_CELL)
                continue;

            float cx, cy;
            CellToPixelCenter(r, c, cx, cy);

            float dx = bulletCenterX - cx;
            float dy = bulletCenterY - cy;
            float distSq = dx * dx + dy * dy;

            if(distSq <= collideRadius * collideRadius && distSq < bestHitDistSq)
            {
                bestHitDistSq = distSq;
                hitRow = r;
                hitCol = c;
            }
        }
    }

    // ----- 2. Kiểm tra chạm trần (vượt qua đỉnh hàng 0) -----
    float ceilingY = (float)GRID_Y + (float)yOffset;
    bool hitCeiling = (bulletCenterY <= ceilingY + (float)CELL_H * 0.5f);

    if(hitRow == -1 && !hitCeiling)
        return false; // chưa va chạm gì cả, tiếp tục bay

    // ----- 3. Xác định ô ĐÍCH để gắn viên đạn -----
    int targetRow, targetCol;

    if(hitRow == -1)
    {
        // Chỉ chạm trần, không chạm quả nào -> snap vào hàng 0 theo cột gần bulletCenterX nhất
        targetRow = 0;
        float colOffset0 = 0.0f; // hàng 0 luôn offset = 0 (hàng chẵn)
        targetCol = (int)roundf((bulletCenterX - colOffset0) / (float)CELL_W);
        if(targetCol < 0) targetCol = 0;
        if(targetCol >= COLS) targetCol = COLS - 1;
    }
    else
    {
        // Chạm 1 quả tại (hitRow, hitCol). Ô đích phải là 1 trong các ô LÂN CẬN
        // còn TRỐNG của (hitRow, hitCol), chọn ô gần vị trí viên đạn nhất.
        int neighborRows[6], neighborCols[6];
        int nCount = GetNeighbors(hitRow, hitCol, neighborRows, neighborCols);

        int bestRow = -1, bestCol = -1;
        float bestDist = 1e9f;

        for(int i = 0; i < nCount; i++)
        {
            int nr = neighborRows[i];
            int nc = neighborCols[i];

            if(grid[nr][nc] != EMPTY_CELL)
                continue; // chỉ xét ô trống

            float ncx, ncy;
            CellToPixelCenter(nr, nc, ncx, ncy);
            float ddx = bulletCenterX - ncx;
            float ddy = bulletCenterY - ncy;
            float d = ddx * ddx + ddy * ddy;

            if(d < bestDist)
            {
                bestDist = d;
                bestRow = nr;
                bestCol = nc;
            }
        }

        if(bestRow == -1)
        {
            // Không có ô trống lân cận nào (lưới đặc kín quanh điểm va chạm) -> bỏ qua
            return false;
        }

        targetRow = bestRow;
        targetCol = bestCol;
    }

    // ----- Gắn viên đạn vào ô đích -----
    grid[targetRow][targetCol] = bulletColor;

    RenderGrid();

    // ----- Kiểm tra nhóm cùng màu để nổ -----
    int groupRows[ROWS * COLS];
    int groupCols[ROWS * COLS];
    int groupCount = FindConnectedGroup(targetRow, targetCol, grid[targetRow][targetCol], groupRows, groupCols);

    if(groupCount >= MIN_GROUP_TO_POP)
    {
        RemoveGroup(groupRows, groupCols, groupCount);
        RenderGrid();
        score += groupCount * 10;
        UpdateScoreText();
        UpdateActiveColors();
    }

    if(CheckGameOver())
    {
        application().gotoGSMenuScreenBlockTransition();
    }

    return true;
}

void GSPlayView::tearDownScreen()
{
    GSPlayViewBase::tearDownScreen();
#ifndef SIMULATOR
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_5, GPIO_PIN_RESET);
#endif
}

void GSPlayView::handleClickEvent(const touchgfx::ClickEvent& event)
{
    GSPlayViewBase::handleClickEvent(event);

#ifdef SIMULATOR
    if (event.getType() == touchgfx::ClickEvent::PRESSED)
    {
        float dx = (float)(event.getX() - 104);
        float dy = (float)(250 - event.getY());
        if (dy > 0.0f)
        {
            float rad = atan2f(dy, dx);
            gunAngle = rad * 180.0f / 3.1415926f;
            if (gunAngle < 30.0f) gunAngle = 30.0f;
            if (gunAngle > 150.0f) gunAngle = 150.0f;
            UpdateAim();
        }
        FireBullet();
    }
#endif
}

void GSPlayView::handleDragEvent(const touchgfx::DragEvent& event)
{
    GSPlayViewBase::handleDragEvent(event);

#ifdef SIMULATOR
    float dx = (float)(event.getNewX() - 104);
    float dy = (float)(250 - event.getNewY());
    if (dy > 0.0f)
    {
        float rad = atan2f(dy, dx);
        gunAngle = rad * 180.0f / 3.1415926f;
        if (gunAngle < 30.0f) gunAngle = 30.0f;
        if (gunAngle > 150.0f) gunAngle = 150.0f;
        UpdateAim();
    }
#endif
}
