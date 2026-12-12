// vulkan_stutter: frames timed with nothing of Potop's and nothing of SDL's
// GPU interface between the program and the Vulkan driver. To tell where a
// stutter that comes on a clock is from: seen here too, it is the driver's
// or the system's; not seen here, it is SDL_GPU's or the engine's gpu.c.
//
// A window (SDL only makes it and its Vulkan surface), a triangle over all
// of it, and a fragment shader that only makes work: as many turns of a
// loop for each pixel as make a frame take the time asked for. One frame
// is in flight at a time (the frame before is waited for), so a frame's
// length is the GPU's time for it and a stall of the GPU shows whole.
//
//     tools/vulkan_stutter [SECONDS] [FRAME_MS] [--window]
//
// SECONDS recorded (60), FRAME_MS the frame's length aimed at (2.0),
// --window in a window of 1280 x 720 (the whole screen without it). From
// the repository's top (it reads data/shaders/spirv/vulkan_stutter.*.spv,
// which make shaders builds). Escape ends it early and tells what it has.

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>

#include <stdbool.h>
#include <stdint.h>

// What a stutter is: a frame this much longer than the usual one (ms)
static const double STUTTER_OVER_MILLISECONDS = 1.5;
// The loop's turns are set over this long before the recording begins, to
// make a frame take the time asked for; looked at this often
static const double SETTLE_SECONDS = 4.0;
static const double SETTLE_LOOK_SECONDS = 0.25;
static const int TURNS_LEAST = 1;
static const int TURNS_MOST = 20000;
// As many frames as there can be in a second, for the recording's room
static const double FRAMES_A_SECOND_MOST = 4000.0;
// The series looked for (see fold_frames): a moment of the period this
// long, the periods tried this far apart
static const double FOLD_MOMENT_SECONDS = 0.005;
static const double FOLD_PERIOD_STEP_SECONDS = 0.0002;
#define FOLD_MOMENTS_MOST 1024
#define SWAPCHAIN_IMAGES_MOST 8
#define STUTTER_LINES_MOST 200

// The driver's functions, found through the loader SDL opened
static struct
{
	PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
	PFN_vkCreateInstance CreateInstance;
	PFN_vkDestroyInstance DestroyInstance;
	PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices;
	PFN_vkGetPhysicalDeviceProperties GetPhysicalDeviceProperties;
	PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties;
	PFN_vkGetPhysicalDeviceSurfaceSupportKHR GetPhysicalDeviceSurfaceSupportKHR;
	PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR GetPhysicalDeviceSurfaceCapabilitiesKHR;
	PFN_vkGetPhysicalDeviceSurfaceFormatsKHR GetPhysicalDeviceSurfaceFormatsKHR;
	PFN_vkGetPhysicalDeviceSurfacePresentModesKHR GetPhysicalDeviceSurfacePresentModesKHR;
	PFN_vkDestroySurfaceKHR DestroySurfaceKHR;
	PFN_vkCreateDevice CreateDevice;
	PFN_vkDestroyDevice DestroyDevice;
	PFN_vkGetDeviceQueue GetDeviceQueue;
	PFN_vkCreateSwapchainKHR CreateSwapchainKHR;
	PFN_vkDestroySwapchainKHR DestroySwapchainKHR;
	PFN_vkGetSwapchainImagesKHR GetSwapchainImagesKHR;
	PFN_vkAcquireNextImageKHR AcquireNextImageKHR;
	PFN_vkQueuePresentKHR QueuePresentKHR;
	PFN_vkCreateImageView CreateImageView;
	PFN_vkDestroyImageView DestroyImageView;
	PFN_vkCreateRenderPass CreateRenderPass;
	PFN_vkDestroyRenderPass DestroyRenderPass;
	PFN_vkCreateFramebuffer CreateFramebuffer;
	PFN_vkDestroyFramebuffer DestroyFramebuffer;
	PFN_vkCreateShaderModule CreateShaderModule;
	PFN_vkDestroyShaderModule DestroyShaderModule;
	PFN_vkCreatePipelineLayout CreatePipelineLayout;
	PFN_vkDestroyPipelineLayout DestroyPipelineLayout;
	PFN_vkCreateGraphicsPipelines CreateGraphicsPipelines;
	PFN_vkDestroyPipeline DestroyPipeline;
	PFN_vkCreateCommandPool CreateCommandPool;
	PFN_vkDestroyCommandPool DestroyCommandPool;
	PFN_vkAllocateCommandBuffers AllocateCommandBuffers;
	PFN_vkCreateFence CreateFence;
	PFN_vkDestroyFence DestroyFence;
	PFN_vkCreateSemaphore CreateSemaphore;
	PFN_vkDestroySemaphore DestroySemaphore;
	PFN_vkWaitForFences WaitForFences;
	PFN_vkResetFences ResetFences;
	PFN_vkResetCommandBuffer ResetCommandBuffer;
	PFN_vkBeginCommandBuffer BeginCommandBuffer;
	PFN_vkEndCommandBuffer EndCommandBuffer;
	PFN_vkCmdBeginRenderPass CmdBeginRenderPass;
	PFN_vkCmdEndRenderPass CmdEndRenderPass;
	PFN_vkCmdBindPipeline CmdBindPipeline;
	PFN_vkCmdSetViewport CmdSetViewport;
	PFN_vkCmdSetScissor CmdSetScissor;
	PFN_vkCmdPushConstants CmdPushConstants;
	PFN_vkCmdDraw CmdDraw;
	PFN_vkQueueSubmit QueueSubmit;
	PFN_vkDeviceWaitIdle DeviceWaitIdle;
} vk;

// All that was made, to be let go in the end
typedef struct
{
	SDL_Window *window;
	VkInstance instance;
	VkSurfaceKHR surface;
	VkPhysicalDevice physical_device;
	uint32_t queue_family;
	VkDevice device;
	VkQueue queue;
	VkSwapchainKHR swapchain;
	VkFormat format;
	VkExtent2D extent;
	VkPresentModeKHR present_mode;
	uint32_t image_count;
	VkImage images[SWAPCHAIN_IMAGES_MOST];
	VkImageView views[SWAPCHAIN_IMAGES_MOST];
	VkFramebuffer framebuffers[SWAPCHAIN_IMAGES_MOST];
	VkRenderPass render_pass;
	VkPipelineLayout pipeline_layout;
	VkPipeline pipeline;
	VkCommandPool command_pool;
	VkCommandBuffer command_buffer;
	VkFence frame_done;
	VkSemaphore image_ready;
	VkSemaphore picture_ready;
} probe_t;

// fragment shader's block (data/shaders/vulkan_stutter.frag)
typedef struct
{
	int32_t turns;
	float seconds;
} shader_constants_t;

static bool fail(const char *what, VkResult result)
{
	SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: %s failed (%d)", what, (int)result);
	return false;
}

// The functions that need no instance, then (given one) all the others
static bool load_functions(VkInstance instance)
{
	vk.GetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
	if (vk.GetInstanceProcAddr == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: no Vulkan loader: %s", SDL_GetError());
		return false;
	}
	if (instance == VK_NULL_HANDLE)
	{
		vk.CreateInstance = (PFN_vkCreateInstance)vk.GetInstanceProcAddr(VK_NULL_HANDLE, "vkCreateInstance");
		return vk.CreateInstance != NULL;
	}
	vk.DestroyInstance = (PFN_vkDestroyInstance)vk.GetInstanceProcAddr(instance, "vkDestroyInstance");
	vk.EnumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)vk.GetInstanceProcAddr(instance, "vkEnumeratePhysicalDevices");
	vk.GetPhysicalDeviceProperties = (PFN_vkGetPhysicalDeviceProperties)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties");
	vk.GetPhysicalDeviceQueueFamilyProperties
		= (PFN_vkGetPhysicalDeviceQueueFamilyProperties)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceQueueFamilyProperties");
	vk.GetPhysicalDeviceSurfaceSupportKHR
		= (PFN_vkGetPhysicalDeviceSurfaceSupportKHR)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceSupportKHR");
	vk.GetPhysicalDeviceSurfaceCapabilitiesKHR
		= (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
	vk.GetPhysicalDeviceSurfaceFormatsKHR
		= (PFN_vkGetPhysicalDeviceSurfaceFormatsKHR)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceFormatsKHR");
	vk.GetPhysicalDeviceSurfacePresentModesKHR
		= (PFN_vkGetPhysicalDeviceSurfacePresentModesKHR)vk.GetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfacePresentModesKHR");
	vk.DestroySurfaceKHR = (PFN_vkDestroySurfaceKHR)vk.GetInstanceProcAddr(instance, "vkDestroySurfaceKHR");
	vk.CreateDevice = (PFN_vkCreateDevice)vk.GetInstanceProcAddr(instance, "vkCreateDevice");
	vk.DestroyDevice = (PFN_vkDestroyDevice)vk.GetInstanceProcAddr(instance, "vkDestroyDevice");
	vk.GetDeviceQueue = (PFN_vkGetDeviceQueue)vk.GetInstanceProcAddr(instance, "vkGetDeviceQueue");
	vk.CreateSwapchainKHR = (PFN_vkCreateSwapchainKHR)vk.GetInstanceProcAddr(instance, "vkCreateSwapchainKHR");
	vk.DestroySwapchainKHR = (PFN_vkDestroySwapchainKHR)vk.GetInstanceProcAddr(instance, "vkDestroySwapchainKHR");
	vk.GetSwapchainImagesKHR = (PFN_vkGetSwapchainImagesKHR)vk.GetInstanceProcAddr(instance, "vkGetSwapchainImagesKHR");
	vk.AcquireNextImageKHR = (PFN_vkAcquireNextImageKHR)vk.GetInstanceProcAddr(instance, "vkAcquireNextImageKHR");
	vk.QueuePresentKHR = (PFN_vkQueuePresentKHR)vk.GetInstanceProcAddr(instance, "vkQueuePresentKHR");
	vk.CreateImageView = (PFN_vkCreateImageView)vk.GetInstanceProcAddr(instance, "vkCreateImageView");
	vk.DestroyImageView = (PFN_vkDestroyImageView)vk.GetInstanceProcAddr(instance, "vkDestroyImageView");
	vk.CreateRenderPass = (PFN_vkCreateRenderPass)vk.GetInstanceProcAddr(instance, "vkCreateRenderPass");
	vk.DestroyRenderPass = (PFN_vkDestroyRenderPass)vk.GetInstanceProcAddr(instance, "vkDestroyRenderPass");
	vk.CreateFramebuffer = (PFN_vkCreateFramebuffer)vk.GetInstanceProcAddr(instance, "vkCreateFramebuffer");
	vk.DestroyFramebuffer = (PFN_vkDestroyFramebuffer)vk.GetInstanceProcAddr(instance, "vkDestroyFramebuffer");
	vk.CreateShaderModule = (PFN_vkCreateShaderModule)vk.GetInstanceProcAddr(instance, "vkCreateShaderModule");
	vk.DestroyShaderModule = (PFN_vkDestroyShaderModule)vk.GetInstanceProcAddr(instance, "vkDestroyShaderModule");
	vk.CreatePipelineLayout = (PFN_vkCreatePipelineLayout)vk.GetInstanceProcAddr(instance, "vkCreatePipelineLayout");
	vk.DestroyPipelineLayout = (PFN_vkDestroyPipelineLayout)vk.GetInstanceProcAddr(instance, "vkDestroyPipelineLayout");
	vk.CreateGraphicsPipelines = (PFN_vkCreateGraphicsPipelines)vk.GetInstanceProcAddr(instance, "vkCreateGraphicsPipelines");
	vk.DestroyPipeline = (PFN_vkDestroyPipeline)vk.GetInstanceProcAddr(instance, "vkDestroyPipeline");
	vk.CreateCommandPool = (PFN_vkCreateCommandPool)vk.GetInstanceProcAddr(instance, "vkCreateCommandPool");
	vk.DestroyCommandPool = (PFN_vkDestroyCommandPool)vk.GetInstanceProcAddr(instance, "vkDestroyCommandPool");
	vk.AllocateCommandBuffers = (PFN_vkAllocateCommandBuffers)vk.GetInstanceProcAddr(instance, "vkAllocateCommandBuffers");
	vk.CreateFence = (PFN_vkCreateFence)vk.GetInstanceProcAddr(instance, "vkCreateFence");
	vk.DestroyFence = (PFN_vkDestroyFence)vk.GetInstanceProcAddr(instance, "vkDestroyFence");
	vk.CreateSemaphore = (PFN_vkCreateSemaphore)vk.GetInstanceProcAddr(instance, "vkCreateSemaphore");
	vk.DestroySemaphore = (PFN_vkDestroySemaphore)vk.GetInstanceProcAddr(instance, "vkDestroySemaphore");
	vk.WaitForFences = (PFN_vkWaitForFences)vk.GetInstanceProcAddr(instance, "vkWaitForFences");
	vk.ResetFences = (PFN_vkResetFences)vk.GetInstanceProcAddr(instance, "vkResetFences");
	vk.ResetCommandBuffer = (PFN_vkResetCommandBuffer)vk.GetInstanceProcAddr(instance, "vkResetCommandBuffer");
	vk.BeginCommandBuffer = (PFN_vkBeginCommandBuffer)vk.GetInstanceProcAddr(instance, "vkBeginCommandBuffer");
	vk.EndCommandBuffer = (PFN_vkEndCommandBuffer)vk.GetInstanceProcAddr(instance, "vkEndCommandBuffer");
	vk.CmdBeginRenderPass = (PFN_vkCmdBeginRenderPass)vk.GetInstanceProcAddr(instance, "vkCmdBeginRenderPass");
	vk.CmdEndRenderPass = (PFN_vkCmdEndRenderPass)vk.GetInstanceProcAddr(instance, "vkCmdEndRenderPass");
	vk.CmdBindPipeline = (PFN_vkCmdBindPipeline)vk.GetInstanceProcAddr(instance, "vkCmdBindPipeline");
	vk.CmdSetViewport = (PFN_vkCmdSetViewport)vk.GetInstanceProcAddr(instance, "vkCmdSetViewport");
	vk.CmdSetScissor = (PFN_vkCmdSetScissor)vk.GetInstanceProcAddr(instance, "vkCmdSetScissor");
	vk.CmdPushConstants = (PFN_vkCmdPushConstants)vk.GetInstanceProcAddr(instance, "vkCmdPushConstants");
	vk.CmdDraw = (PFN_vkCmdDraw)vk.GetInstanceProcAddr(instance, "vkCmdDraw");
	vk.QueueSubmit = (PFN_vkQueueSubmit)vk.GetInstanceProcAddr(instance, "vkQueueSubmit");
	vk.DeviceWaitIdle = (PFN_vkDeviceWaitIdle)vk.GetInstanceProcAddr(instance, "vkDeviceWaitIdle");
	return vk.CreateDevice != NULL && vk.QueueSubmit != NULL && vk.QueuePresentKHR != NULL;
}

static bool create_instance(probe_t *probe)
{
	VkApplicationInfo application;
	VkInstanceCreateInfo info;
	Uint32 extension_count = 0;
	const char *const *extensions = SDL_Vulkan_GetInstanceExtensions(&extension_count);
	VkResult result;

	if (extensions == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: no Vulkan surface extensions: %s", SDL_GetError());
		return false;
	}
	SDL_zero(application);
	application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	application.pApplicationName = "vulkan_stutter";
	application.apiVersion = VK_API_VERSION_1_0;
	SDL_zero(info);
	info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	info.pApplicationInfo = &application;
	info.enabledExtensionCount = extension_count;
	info.ppEnabledExtensionNames = extensions;
	result = vk.CreateInstance(&info, NULL, &probe->instance);
	if (result != VK_SUCCESS)
	{
		return fail("vkCreateInstance", result);
	}
	return true;
}

// The first card that can draw into the window, a discrete one before any
// other
static bool choose_device(probe_t *probe)
{
	VkPhysicalDevice devices[16];
	uint32_t device_count = (uint32_t)SDL_arraysize(devices);
	bool found = false;
	bool found_discrete = false;

	vk.EnumeratePhysicalDevices(probe->instance, &device_count, devices);
	for (uint32_t d = 0; d < device_count && !found_discrete; d++)
	{
		VkQueueFamilyProperties families[32];
		uint32_t family_count = (uint32_t)SDL_arraysize(families);
		VkPhysicalDeviceProperties properties;

		vk.GetPhysicalDeviceProperties(devices[d], &properties);
		vk.GetPhysicalDeviceQueueFamilyProperties(devices[d], &family_count, families);
		for (uint32_t family = 0; family < family_count; family++)
		{
			VkBool32 presents = VK_FALSE;

			vk.GetPhysicalDeviceSurfaceSupportKHR(devices[d], family, probe->surface, &presents);
			if ((families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0 || !presents)
			{
				continue;
			}
			if (!found || properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
			{
				probe->physical_device = devices[d];
				probe->queue_family = family;
				found = true;
				found_discrete = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
				SDL_Log("vulkan_stutter: the card: %s (driver %u.%u.%u)", properties.deviceName, VK_VERSION_MAJOR(properties.driverVersion),
					VK_VERSION_MINOR(properties.driverVersion), VK_VERSION_PATCH(properties.driverVersion));
			}
			break;
		}
	}
	if (!found)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: no card can draw into the window");
	}
	return found;
}

static bool create_device(probe_t *probe)
{
	static const char *const extensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
	float priority = 1.0f;
	VkDeviceQueueCreateInfo queue;
	VkDeviceCreateInfo info;
	VkResult result;

	SDL_zero(queue);
	queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queue.queueFamilyIndex = probe->queue_family;
	queue.queueCount = 1;
	queue.pQueuePriorities = &priority;
	SDL_zero(info);
	info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	info.queueCreateInfoCount = 1;
	info.pQueueCreateInfos = &queue;
	info.enabledExtensionCount = (uint32_t)SDL_arraysize(extensions);
	info.ppEnabledExtensionNames = extensions;
	result = vk.CreateDevice(probe->physical_device, &info, NULL, &probe->device);
	if (result != VK_SUCCESS)
	{
		return fail("vkCreateDevice", result);
	}
	vk.GetDeviceQueue(probe->device, probe->queue_family, 0, &probe->queue);
	return true;
}

// The window's pictures: shown as soon as they are done (no waiting for the
// screen) if the driver can, and what they are drawn through
static bool create_swapchain(probe_t *probe)
{
	VkSurfaceCapabilitiesKHR capabilities;
	VkSurfaceFormatKHR formats[64];
	uint32_t format_count = (uint32_t)SDL_arraysize(formats);
	VkPresentModeKHR modes[16];
	uint32_t mode_count = (uint32_t)SDL_arraysize(modes);
	VkSwapchainCreateInfoKHR info;
	VkAttachmentDescription attachment;
	VkAttachmentReference reference;
	VkSubpassDescription subpass;
	VkRenderPassCreateInfo pass_info;
	VkResult result;
	int chosen_format = 0;
	int pixel_width = 0;
	int pixel_height = 0;

	vk.GetPhysicalDeviceSurfaceCapabilitiesKHR(probe->physical_device, probe->surface, &capabilities);
	vk.GetPhysicalDeviceSurfaceFormatsKHR(probe->physical_device, probe->surface, &format_count, formats);
	vk.GetPhysicalDeviceSurfacePresentModesKHR(probe->physical_device, probe->surface, &mode_count, modes);
	if (format_count == 0)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: the window has no picture format");
		return false;
	}
	for (uint32_t f = 0; f < format_count; f++)
	{
		if (formats[f].format == VK_FORMAT_B8G8R8A8_UNORM || formats[f].format == VK_FORMAT_R8G8B8A8_UNORM)
		{
			chosen_format = (int)f;
			break;
		}
	}
	probe->format = formats[chosen_format].format;
	probe->present_mode = VK_PRESENT_MODE_FIFO_KHR;
	for (uint32_t m = 0; m < mode_count; m++)
	{
		if (modes[m] == VK_PRESENT_MODE_MAILBOX_KHR && probe->present_mode == VK_PRESENT_MODE_FIFO_KHR)
		{
			probe->present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
		}
		if (modes[m] == VK_PRESENT_MODE_IMMEDIATE_KHR)
		{
			probe->present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
		}
	}
	probe->extent = capabilities.currentExtent;
	if (probe->extent.width == UINT32_MAX)
	{
		SDL_GetWindowSizeInPixels(probe->window, &pixel_width, &pixel_height);
		probe->extent.width = (uint32_t)SDL_clamp(pixel_width, (int)capabilities.minImageExtent.width, (int)capabilities.maxImageExtent.width);
		probe->extent.height = (uint32_t)SDL_clamp(pixel_height, (int)capabilities.minImageExtent.height, (int)capabilities.maxImageExtent.height);
	}
	SDL_zero(info);
	info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	info.surface = probe->surface;
	info.minImageCount = capabilities.minImageCount + 1;
	if (capabilities.maxImageCount > 0 && info.minImageCount > capabilities.maxImageCount)
	{
		info.minImageCount = capabilities.maxImageCount;
	}
	info.imageFormat = probe->format;
	info.imageColorSpace = formats[chosen_format].colorSpace;
	info.imageExtent = probe->extent;
	info.imageArrayLayers = 1;
	info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.preTransform = capabilities.currentTransform;
	info.compositeAlpha = (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0 ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
		: VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
	info.presentMode = probe->present_mode;
	info.clipped = VK_TRUE;
	result = vk.CreateSwapchainKHR(probe->device, &info, NULL, &probe->swapchain);
	if (result != VK_SUCCESS)
	{
		return fail("vkCreateSwapchainKHR", result);
	}
	probe->image_count = SWAPCHAIN_IMAGES_MOST;
	result = vk.GetSwapchainImagesKHR(probe->device, probe->swapchain, &probe->image_count, probe->images);
	if (result != VK_SUCCESS && result != VK_INCOMPLETE)
	{
		return fail("vkGetSwapchainImagesKHR", result);
	}

	SDL_zero(attachment);
	attachment.format = probe->format;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
	reference.attachment = 0;
	reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	SDL_zero(subpass);
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &reference;
	SDL_zero(pass_info);
	pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	pass_info.attachmentCount = 1;
	pass_info.pAttachments = &attachment;
	pass_info.subpassCount = 1;
	pass_info.pSubpasses = &subpass;
	result = vk.CreateRenderPass(probe->device, &pass_info, NULL, &probe->render_pass);
	if (result != VK_SUCCESS)
	{
		return fail("vkCreateRenderPass", result);
	}
	for (uint32_t i = 0; i < probe->image_count; i++)
	{
		VkImageViewCreateInfo view_info;
		VkFramebufferCreateInfo framebuffer_info;

		SDL_zero(view_info);
		view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		view_info.image = probe->images[i];
		view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
		view_info.format = probe->format;
		view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		view_info.subresourceRange.levelCount = 1;
		view_info.subresourceRange.layerCount = 1;
		result = vk.CreateImageView(probe->device, &view_info, NULL, &probe->views[i]);
		if (result != VK_SUCCESS)
		{
			return fail("vkCreateImageView", result);
		}
		SDL_zero(framebuffer_info);
		framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		framebuffer_info.renderPass = probe->render_pass;
		framebuffer_info.attachmentCount = 1;
		framebuffer_info.pAttachments = &probe->views[i];
		framebuffer_info.width = probe->extent.width;
		framebuffer_info.height = probe->extent.height;
		framebuffer_info.layers = 1;
		result = vk.CreateFramebuffer(probe->device, &framebuffer_info, NULL, &probe->framebuffers[i]);
		if (result != VK_SUCCESS)
		{
			return fail("vkCreateFramebuffer", result);
		}
	}
	return true;
}

static VkShaderModule load_shader(probe_t *probe, const char *path)
{
	size_t size = 0;
	void *code = SDL_LoadFile(path, &size);
	VkShaderModuleCreateInfo info;
	VkShaderModule module = VK_NULL_HANDLE;

	if (code == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: cannot read %s (run it from the repository's top, after make shaders): %s", path,
			SDL_GetError());
		return VK_NULL_HANDLE;
	}
	SDL_zero(info);
	info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	info.codeSize = size;
	info.pCode = (const uint32_t *)code;
	if (vk.CreateShaderModule(probe->device, &info, NULL, &module) != VK_SUCCESS)
	{
		module = VK_NULL_HANDLE;
	}
	SDL_free(code);
	return module;
}

static bool create_pipeline(probe_t *probe)
{
	VkShaderModule vertex = load_shader(probe, "data/shaders/spirv/vulkan_stutter.vert.spv");
	VkShaderModule fragment = load_shader(probe, "data/shaders/spirv/vulkan_stutter.frag.spv");
	VkPushConstantRange constants;
	VkPipelineLayoutCreateInfo layout_info;
	VkPipelineShaderStageCreateInfo stages[2];
	VkPipelineVertexInputStateCreateInfo vertex_input;
	VkPipelineInputAssemblyStateCreateInfo assembly;
	VkPipelineViewportStateCreateInfo viewport;
	VkPipelineRasterizationStateCreateInfo rasterization;
	VkPipelineMultisampleStateCreateInfo multisample;
	VkPipelineColorBlendAttachmentState blend_attachment;
	VkPipelineColorBlendStateCreateInfo blend;
	VkDynamicState dynamic_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamic;
	VkGraphicsPipelineCreateInfo info;
	VkResult result = VK_ERROR_UNKNOWN;

	if (vertex != VK_NULL_HANDLE && fragment != VK_NULL_HANDLE)
	{
		constants.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
		constants.offset = 0;
		constants.size = sizeof(shader_constants_t);
		SDL_zero(layout_info);
		layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		layout_info.pushConstantRangeCount = 1;
		layout_info.pPushConstantRanges = &constants;
		result = vk.CreatePipelineLayout(probe->device, &layout_info, NULL, &probe->pipeline_layout);
	}
	if (result == VK_SUCCESS)
	{
		SDL_zero(stages);
		stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
		stages[0].module = vertex;
		stages[0].pName = "main";
		stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		stages[1].module = fragment;
		stages[1].pName = "main";
		SDL_zero(vertex_input);
		vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		SDL_zero(assembly);
		assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		SDL_zero(viewport);
		viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewport.viewportCount = 1;
		viewport.scissorCount = 1;
		SDL_zero(rasterization);
		rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterization.polygonMode = VK_POLYGON_MODE_FILL;
		rasterization.cullMode = VK_CULL_MODE_NONE;
		rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterization.lineWidth = 1.0f;
		SDL_zero(multisample);
		multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		SDL_zero(blend_attachment);
		blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		SDL_zero(blend);
		blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		blend.attachmentCount = 1;
		blend.pAttachments = &blend_attachment;
		SDL_zero(dynamic);
		dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
		dynamic.dynamicStateCount = (uint32_t)SDL_arraysize(dynamic_states);
		dynamic.pDynamicStates = dynamic_states;
		SDL_zero(info);
		info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		info.stageCount = 2;
		info.pStages = stages;
		info.pVertexInputState = &vertex_input;
		info.pInputAssemblyState = &assembly;
		info.pViewportState = &viewport;
		info.pRasterizationState = &rasterization;
		info.pMultisampleState = &multisample;
		info.pColorBlendState = &blend;
		info.pDynamicState = &dynamic;
		info.layout = probe->pipeline_layout;
		info.renderPass = probe->render_pass;
		result = vk.CreateGraphicsPipelines(probe->device, VK_NULL_HANDLE, 1, &info, NULL, &probe->pipeline);
	}
	if (vertex != VK_NULL_HANDLE)
	{
		vk.DestroyShaderModule(probe->device, vertex, NULL);
	}
	if (fragment != VK_NULL_HANDLE)
	{
		vk.DestroyShaderModule(probe->device, fragment, NULL);
	}
	if (result != VK_SUCCESS)
	{
		return fail("the pipeline", result);
	}
	return true;
}

static bool create_frame_things(probe_t *probe)
{
	VkCommandPoolCreateInfo pool_info;
	VkCommandBufferAllocateInfo buffer_info;
	VkFenceCreateInfo fence_info;
	VkSemaphoreCreateInfo semaphore_info;
	VkResult result;

	SDL_zero(pool_info);
	pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	pool_info.queueFamilyIndex = probe->queue_family;
	result = vk.CreateCommandPool(probe->device, &pool_info, NULL, &probe->command_pool);
	if (result != VK_SUCCESS)
	{
		return fail("vkCreateCommandPool", result);
	}
	SDL_zero(buffer_info);
	buffer_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	buffer_info.commandPool = probe->command_pool;
	buffer_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	buffer_info.commandBufferCount = 1;
	result = vk.AllocateCommandBuffers(probe->device, &buffer_info, &probe->command_buffer);
	if (result != VK_SUCCESS)
	{
		return fail("vkAllocateCommandBuffers", result);
	}
	SDL_zero(fence_info);
	fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
	SDL_zero(semaphore_info);
	semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	if (vk.CreateFence(probe->device, &fence_info, NULL, &probe->frame_done) != VK_SUCCESS
		|| vk.CreateSemaphore(probe->device, &semaphore_info, NULL, &probe->image_ready) != VK_SUCCESS
		|| vk.CreateSemaphore(probe->device, &semaphore_info, NULL, &probe->picture_ready) != VK_SUCCESS)
	{
		return fail("the frame's fence and semaphores", VK_ERROR_UNKNOWN);
	}
	return true;
}

// A frame: the one before waited for, then drawn, sent and shown. False
// when the window's pictures are gone (resized, minimized): the end
static bool draw_frame(probe_t *probe, int turns, float seconds)
{
	VkCommandBufferBeginInfo begin_info;
	VkRenderPassBeginInfo pass_info;
	VkViewport viewport;
	VkRect2D scissor;
	VkSubmitInfo submit;
	VkPresentInfoKHR present;
	VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	shader_constants_t constants;
	uint32_t image = 0;
	VkResult result;

	vk.WaitForFences(probe->device, 1, &probe->frame_done, VK_TRUE, UINT64_MAX);
	result = vk.AcquireNextImageKHR(probe->device, probe->swapchain, UINT64_MAX, probe->image_ready, VK_NULL_HANDLE, &image);
	if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
	{
		return false;
	}
	vk.ResetFences(probe->device, 1, &probe->frame_done);
	vk.ResetCommandBuffer(probe->command_buffer, 0);
	SDL_zero(begin_info);
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vk.BeginCommandBuffer(probe->command_buffer, &begin_info);
	SDL_zero(pass_info);
	pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	pass_info.renderPass = probe->render_pass;
	pass_info.framebuffer = probe->framebuffers[image];
	pass_info.renderArea.extent = probe->extent;
	vk.CmdBeginRenderPass(probe->command_buffer, &pass_info, VK_SUBPASS_CONTENTS_INLINE);
	vk.CmdBindPipeline(probe->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, probe->pipeline);
	viewport.x = 0.0f;
	viewport.y = 0.0f;
	viewport.width = (float)probe->extent.width;
	viewport.height = (float)probe->extent.height;
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;
	scissor.offset.x = 0;
	scissor.offset.y = 0;
	scissor.extent = probe->extent;
	vk.CmdSetViewport(probe->command_buffer, 0, 1, &viewport);
	vk.CmdSetScissor(probe->command_buffer, 0, 1, &scissor);
	constants.turns = turns;
	constants.seconds = seconds;
	vk.CmdPushConstants(probe->command_buffer, probe->pipeline_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants), &constants);
	vk.CmdDraw(probe->command_buffer, 3, 1, 0, 0);
	vk.CmdEndRenderPass(probe->command_buffer);
	vk.EndCommandBuffer(probe->command_buffer);

	SDL_zero(submit);
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.waitSemaphoreCount = 1;
	submit.pWaitSemaphores = &probe->image_ready;
	submit.pWaitDstStageMask = &wait_stage;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &probe->command_buffer;
	submit.signalSemaphoreCount = 1;
	submit.pSignalSemaphores = &probe->picture_ready;
	result = vk.QueueSubmit(probe->queue, 1, &submit, probe->frame_done);
	if (result != VK_SUCCESS)
	{
		return fail("vkQueueSubmit", result);
	}
	SDL_zero(present);
	present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	present.waitSemaphoreCount = 1;
	present.pWaitSemaphores = &probe->picture_ready;
	present.swapchainCount = 1;
	present.pSwapchains = &probe->swapchain;
	present.pImageIndices = &image;
	result = vk.QueuePresentKHR(probe->queue, &present);
	return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
}

static void destroy_probe(probe_t *probe)
{
	if (probe->device != VK_NULL_HANDLE)
	{
		vk.DeviceWaitIdle(probe->device);
		if (probe->frame_done != VK_NULL_HANDLE)
		{
			vk.DestroyFence(probe->device, probe->frame_done, NULL);
		}
		if (probe->image_ready != VK_NULL_HANDLE)
		{
			vk.DestroySemaphore(probe->device, probe->image_ready, NULL);
		}
		if (probe->picture_ready != VK_NULL_HANDLE)
		{
			vk.DestroySemaphore(probe->device, probe->picture_ready, NULL);
		}
		if (probe->command_pool != VK_NULL_HANDLE)
		{
			vk.DestroyCommandPool(probe->device, probe->command_pool, NULL);
		}
		if (probe->pipeline != VK_NULL_HANDLE)
		{
			vk.DestroyPipeline(probe->device, probe->pipeline, NULL);
		}
		if (probe->pipeline_layout != VK_NULL_HANDLE)
		{
			vk.DestroyPipelineLayout(probe->device, probe->pipeline_layout, NULL);
		}
		for (uint32_t i = 0; i < probe->image_count; i++)
		{
			if (probe->framebuffers[i] != VK_NULL_HANDLE)
			{
				vk.DestroyFramebuffer(probe->device, probe->framebuffers[i], NULL);
			}
			if (probe->views[i] != VK_NULL_HANDLE)
			{
				vk.DestroyImageView(probe->device, probe->views[i], NULL);
			}
		}
		if (probe->render_pass != VK_NULL_HANDLE)
		{
			vk.DestroyRenderPass(probe->device, probe->render_pass, NULL);
		}
		if (probe->swapchain != VK_NULL_HANDLE)
		{
			vk.DestroySwapchainKHR(probe->device, probe->swapchain, NULL);
		}
		vk.DestroyDevice(probe->device, NULL);
	}
	if (probe->surface != VK_NULL_HANDLE)
	{
		vk.DestroySurfaceKHR(probe->instance, probe->surface, NULL);
	}
	if (probe->instance != VK_NULL_HANDLE)
	{
		vk.DestroyInstance(probe->instance, NULL);
	}
	if (probe->window != NULL)
	{
		SDL_DestroyWindow(probe->window);
	}
}

static int compare_floats(const void *first, const void *second)
{
	float a = *(const float *)first;
	float b = *(const float *)second;

	return a < b ? -1 : (a > b ? 1 : 0);
}

// A series on a clock, looked for under the frames' own scatter (as the
// game's stutter_times does, engine/profile.c): the frames longer than
// long_milliseconds laid over one another by when they came in a period,
// for every period of a range; how many fall into the fullest moment of
// the period, and which period and moment that is. A series puts one long
// frame a period into the same moment; chance spreads them over all
static int fold_frames(const float *frames, int count, float long_milliseconds, double period_from, double period_to, double *found_period,
	double *found_moment)
{
	static int counts[FOLD_MOMENTS_MOST];
	int most = 0;

	*found_period = 0.0;
	*found_moment = 0.0;
	for (double period = period_from; period <= period_to; period += FOLD_PERIOD_STEP_SECONDS)
	{
		int moments = SDL_min((int)(period / FOLD_MOMENT_SECONDS), FOLD_MOMENTS_MOST);
		double time = 0.0;
		int last_moment = -1;

		for (int m = 0; m < moments; m++)
		{
			counts[m] = 0;
		}
		for (int k = 0; k < count; k++)
		{
			// (a frame is told by when it ended: its length is known then)
			time += (double)frames[k] * 0.001;
			if (frames[k] > long_milliseconds)
			{
				int m = SDL_min((int)(SDL_fmod(time, period) / period * (double)moments), moments - 1);

				// (long frames one after the other in a moment: one)
				if (m != last_moment)
				{
					counts[m]++;
				}
				last_moment = m;
			}
			else
			{
				last_moment = -1;
			}
		}
		for (int m = 0; m < moments; m++)
		{
			if (counts[m] > most)
			{
				most = counts[m];
				*found_period = period;
				*found_moment = (double)m * period / (double)moments;
			}
		}
	}
	return most;
}

// What was recorded, told: the usual frame, each stutter, the series
static void tell(const float *frames, int count)
{
	float *sorted = SDL_malloc(sizeof(float) * (size_t)SDL_max(count, 1));
	double usual;
	double time = 0.0;
	int stutters = 0;
	float long_milliseconds;
	double series_period;
	double series_moment;
	double chance_period;
	double chance_moment;
	int series;
	int chance;

	if (sorted == NULL || count < 200)
	{
		SDL_Log("vulkan_stutter: too few frames recorded (%d)", count);
		SDL_free(sorted);
		return;
	}
	SDL_memcpy(sorted, frames, sizeof(float) * (size_t)count);
	SDL_qsort(sorted, (size_t)count, sizeof(float), compare_floats);
	usual = (double)sorted[count / 2];
	SDL_Log("vulkan_stutter: %d frames, the usual one %.2f ms (a tenth of them under %.2f, a tenth over %.2f, one in a hundred over %.2f); a "
		"stutter is %.1f ms longer", count, usual, (double)sorted[count / 10], (double)sorted[count - 1 - count / 10],
		(double)sorted[count - 1 - count / 100], STUTTER_OVER_MILLISECONDS);
	SDL_Log("vulkan_stutter: each stutter: when (s), how much longer (ms)");
	for (int k = 0; k < count; k++)
	{
		time += (double)frames[k] * 0.001;
		if ((double)frames[k] <= usual + STUTTER_OVER_MILLISECONDS)
		{
			continue;
		}
		stutters++;
		if (stutters <= STUTTER_LINES_MOST)
		{
			SDL_Log("vulkan_stutter:   %6.2f +%.1f", time, (double)frames[k] - usual);
		}
	}
	SDL_Log("vulkan_stutter: %d stutters in %.1f s", stutters, time);
	long_milliseconds = sorted[count - 1 - count / 200];
	series = fold_frames(frames, count, long_milliseconds, 2.9, 3.1, &series_period, &series_moment);
	chance = fold_frames(frames, count, long_milliseconds, 3.4, 3.6, &chance_period, &chance_moment);
	SDL_Log("vulkan_stutter: a series on a clock looked for under the scatter: the %d frames over %.2f ms (one in two hundred) laid over one "
		"another by their moment in a period, each moment %.0f ms. For periods of 2.9 to 3.1 s the most fall %.2f s into a period of %.4f s: "
		"%d of them in that one moment (a series would put about %.0f there, one for each period recorded)", count / 200,
		(double)long_milliseconds, FOLD_MOMENT_SECONDS * 1000.0, series_moment, series_period, series, time / 3.0);
	SDL_Log("vulkan_stutter:   the same where no series is expected, periods of 3.4 to 3.6 s: %d in its fullest moment. A series is there "
		"when the first number is well over this one", chance);
	SDL_free(sorted);
}

int main(int argument_count, char **arguments)
{
	probe_t probe;
	double record_seconds = 60.0;
	double frame_milliseconds = 2.0;
	bool in_window = false;
	int numbers_read = 0;
	bool ready;
	float *frames = NULL;
	int frame_count = 0;
	int frame_capacity;
	int turns = 64;
	double frequency;
	uint64_t began;
	uint64_t last;
	double settle_sum = 0.0;
	int settle_frames = 0;
	double settle_looked = 0.0;
	bool running = true;

	for (int i = 1; i < argument_count; i++)
	{
		if (SDL_strcmp(arguments[i], "--window") == 0)
		{
			in_window = true;
		}
		else if (numbers_read == 0)
		{
			record_seconds = SDL_clamp(SDL_atof(arguments[i]), 5.0, 600.0);
			numbers_read++;
		}
		else if (numbers_read == 1)
		{
			frame_milliseconds = SDL_clamp(SDL_atof(arguments[i]), 0.2, 50.0);
			numbers_read++;
		}
	}
	SDL_zero(probe);
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: SDL: %s", SDL_GetError());
		return 1;
	}
	probe.window = SDL_CreateWindow("vulkan_stutter", 1280, 720, SDL_WINDOW_VULKAN | (in_window ? 0 : SDL_WINDOW_FULLSCREEN));
	if (probe.window == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: no window: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	ready = load_functions(VK_NULL_HANDLE) && create_instance(&probe) && load_functions(probe.instance);
	if (ready && !SDL_Vulkan_CreateSurface(probe.window, probe.instance, NULL, &probe.surface))
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "vulkan_stutter: no surface: %s", SDL_GetError());
		ready = false;
	}
	ready = ready && choose_device(&probe) && create_device(&probe) && create_swapchain(&probe) && create_pipeline(&probe)
		&& create_frame_things(&probe);
	frame_capacity = (int)(record_seconds * FRAMES_A_SECOND_MOST);
	frames = SDL_malloc(sizeof(float) * (size_t)frame_capacity);
	if (!ready || frames == NULL)
	{
		destroy_probe(&probe);
		SDL_free(frames);
		SDL_Quit();
		return 1;
	}
	SDL_Log("vulkan_stutter: %u x %u, pictures shown %s; %.0f s to set the work to %.1f ms a frame, then %.0f s recorded. Escape ends it",
		probe.extent.width, probe.extent.height, probe.present_mode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "as soon as done (immediate)"
		: (probe.present_mode == VK_PRESENT_MODE_MAILBOX_KHR ? "as soon as done (mailbox)" : "WITH THE SCREEN (no other way offered: the frames "
		"will be the screen's)"), SETTLE_SECONDS, frame_milliseconds, record_seconds);

	frequency = (double)SDL_GetPerformanceFrequency();
	began = SDL_GetPerformanceCounter();
	last = began;
	while (running)
	{
		SDL_Event event;
		uint64_t now;
		double since_began;
		double milliseconds;

		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
			{
				running = false;
			}
		}
		now = SDL_GetPerformanceCounter();
		since_began = (double)(now - began) / frequency;
		if (!draw_frame(&probe, turns, (float)since_began))
		{
			SDL_Log("vulkan_stutter: the window's pictures are gone (resized, hidden): ended");
			break;
		}
		now = SDL_GetPerformanceCounter();
		milliseconds = (double)(now - last) * 1000.0 / frequency;
		last = now;
		since_began = (double)(now - began) / frequency;
		if (since_began < SETTLE_SECONDS)
		{
			// The work set: the loop's turns scaled by how far the frames
			// of the last while were from the length asked for
			settle_sum += milliseconds;
			settle_frames++;
			if (since_began - settle_looked >= SETTLE_LOOK_SECONDS && settle_frames > 0)
			{
				double average = settle_sum / (double)settle_frames;

				turns = (int)SDL_clamp((double)turns * frame_milliseconds / SDL_max(average, 0.01), (double)TURNS_LEAST, (double)TURNS_MOST);
				settle_sum = 0.0;
				settle_frames = 0;
				settle_looked = since_began;
			}
			continue;
		}
		if (frame_count < frame_capacity)
		{
			frames[frame_count++] = (float)milliseconds;
		}
		if (since_began >= SETTLE_SECONDS + record_seconds || frame_count >= frame_capacity)
		{
			running = false;
		}
	}
	SDL_Log("vulkan_stutter: the loop's turns for each pixel: %d", turns);
	tell(frames, frame_count);
	SDL_free(frames);
	destroy_probe(&probe);
	SDL_Quit();
	return 0;
}
