//! What of the picture is shown, and how (dvvk_set_view): a crop, which the
//! planner treats as a resize (plan.c dvvk_plan_state_crop) and the pack
//! samples in 1/16 pixel steps (pack.comp reconstruct), and Kodi's
//! brightness and contrast on the source's R'G'B' (plan.c brightness_step).

/// include/dv_engine_vk.h dvvk_view.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct DvvkView {
    pub crop: [f32; 4],
    pub brightness: f32,
    pub contrast: f32,
    pub reserved: [u32; 2],
}

/// The crop's steps: 16 a pixel.
pub const CROP_STEPS: u32 = 16;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct View {
    pub crop: Option<[f32; 4]>,
    pub brightness: f32,
    pub contrast: f32,
}

impl Default for View {
    fn default() -> View {
        View { crop: None, brightness: 0.0, contrast: 1.0 }
    }
}

impl View {
    /// dvvk_set_view's view; None for a value out of range.
    pub fn new(v: Option<&DvvkView>) -> Option<View> {
        let Some(v) = v else { return Some(View::default()) };
        let finite = v.crop.iter().chain([&v.brightness, &v.contrast]).all(|x| x.is_finite());
        if !finite
            || v.crop.iter().any(|&x| x < 0.0)
            || !(-0.5..=0.5).contains(&v.brightness)
            || !(0.0..=2.0).contains(&v.contrast)
            || v.reserved != [0; 2]
        {
            return None;
        }
        let crop = (v.crop[2] > 0.0 && v.crop[3] > 0.0).then_some(v.crop);
        Some(View { crop, brightness: v.brightness, contrast: v.contrast })
    }

    /// The pack's crop in CROP_STEPS of a `source`-sized picture (x, y, w,
    /// h), the whole picture in whole pixels (the steps 1) without one.
    pub fn crop_steps(&self, source: [u32; 2]) -> ([i32; 4], u32) {
        let Some(c) = self.crop else {
            return ([0, 0, source[0] as i32, source[1] as i32], 1);
        };
        let axis = |at: f32, size: f32, whole: u32| {
            let whole = (whole * CROP_STEPS) as f32;
            let at = (at * CROP_STEPS as f32).round().clamp(0.0, whole - CROP_STEPS as f32);
            let size = (size * CROP_STEPS as f32).round().clamp(CROP_STEPS as f32, whole - at);
            (at as i32, size as i32)
        };
        let (x, w) = axis(c[0], c[2], source[0]);
        let (y, h) = axis(c[1], c[3], source[1]);
        ([x, y, w, h], CROP_STEPS)
    }

    /// The source's part the destination shows, in whole pixels (rounded,
    /// at least 1): what the upscaler's choice compares with the destination.
    pub fn shown(&self, source: [u32; 2]) -> [u32; 2] {
        let (c, steps) = self.crop_steps(source);
        let px = |v: i32| ((v as u32 + steps / 2) / steps).max(1);
        [px(c[2]), px(c[3])]
    }

    /// Whether the pack changes the codes (brightness, contrast).
    pub fn adjusts(&self) -> bool {
        self.brightness != 0.0 || self.contrast != 1.0
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn values() {
        assert_eq!(View::new(None), Some(View::default()));
        let v = DvvkView { crop: [0.0, 0.0, 0.0, 0.0], brightness: 0.0, contrast: 1.0, reserved: [0; 2] };
        assert_eq!(View::new(Some(&v)), Some(View::default()));
        assert!(!View::default().adjusts());
        assert!(View::new(Some(&DvvkView { brightness: 0.6, contrast: 1.0, ..v })).is_none());
        assert!(View::new(Some(&DvvkView { contrast: 2.5, ..v })).is_none());
        assert!(View::new(Some(&DvvkView { crop: [-1.0, 0.0, 10.0, 10.0], ..v })).is_none());
        assert!(View::new(Some(&DvvkView { crop: [f32::NAN, 0.0, 10.0, 10.0], ..v })).is_none());
        assert!(View::new(Some(&DvvkView { reserved: [1, 0], ..v })).is_none());
        assert!(View::new(Some(&DvvkView { brightness: -0.1, ..v })).unwrap().adjusts());
    }

    #[test]
    fn layout() {
        assert_eq!(std::mem::size_of::<DvvkView>(), 32);
    }

    #[test]
    fn crops() {
        // without a crop: the pack's own numbers (steps of a pixel)
        assert_eq!(View::default().crop_steps([1920, 1080]), ([0, 0, 1920, 1080], 1));
        let v = View { crop: Some([240.5, 135.0, 1440.0, 810.03]), ..View::default() };
        assert_eq!(v.crop_steps([1920, 1080]), ([3848, 2160, 23040, 12960], 16));
        assert_eq!(v.shown([1920, 1080]), [1440, 810]);
        // clipped to the picture
        let v = View { crop: Some([1900.0, 0.0, 100.0, 2000.0]), ..View::default() };
        assert_eq!(v.crop_steps([1920, 1080]), ([30400, 0, 320, 17280], 16));
    }
}
