// Whether a ball is inside the four sides of the view. How far the camera draws is left out: from the seat the cabin is drawn last, to 20 metres only, and that would hide every tree beyond.
export const inView = (see, ball) => { for (let i = 0; i < 4; i++) if (see.planes[i].distanceToPoint(ball.center) < -ball.radius) return false; return true; };
